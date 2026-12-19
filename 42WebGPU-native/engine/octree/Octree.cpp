#include <WebGPU/WgpDebugRenderer.h>
#include <engine/Camera.h>
#include "Octree.h"

static const float DEFAULT_OCTREE_SIZE = 1000.0f;
static const int DEFAULT_OCTREE_LEVELS = 8;
static const int MAX_OCTREE_LEVELS = 255;
static const size_t MIN_THREADED_UPDATE = 16;
static const size_t NODES_PER_BATCH_TASK = 128;

Octant::Octant()
    : m_parent(nullptr), 
      m_numChildren(0), 
      m_level(0), 
      m_childIndex(0),
      m_cullingBoxDirty(true), 
      m_drawDebug(true), 
      m_numOccluders(0), 
      m_occlusionQueryPending(false),
      m_occlusionQueryTimer(OCCLUSION_QUERY_INTERVAL),
      m_visibility(VIS_VISIBLE_UNKNOWN){
    for (size_t i = 0; i < NUM_OCTANTS; ++i) {
        m_children[i] = nullptr;
    }
}

Octant::~Octant() {
}

void Octant::Initialize(Octant* parent, const BoundingBox& boundingBox, unsigned char level, unsigned char childIndex) {
    m_parent = parent;
    m_level = level;
    m_childIndex = childIndex;
    m_center = boundingBox.getCenter();
    m_halfSize = boundingBox.getSize() * 0.5f;
    m_fittingBox = BoundingBox(m_center - m_halfSize * 2.0f, m_center + m_halfSize * 2.0f);
    markCullingBoxDirty(true);

    m_visibility = VIS_VISIBLE;
    m_occlusionQueryTimer = OCCLUSION_QUERY_INTERVAL;
    m_occlusionQueryPending = false;
    m_numOccluders = 0;
}

void Octant::OnRenderAABB(const Vector4f& color) const {
    if (!m_drawDebug)
        return;

    const BoundingBox& box = getCullingBox();
    WgpDebugRenderer::Get().OnBoundingBox(box.min, box.max, { color[0], color[1], color[2], color[3] });
}

const BoundingBox& Octant::getCullingBox() const {
    if (m_cullingBoxDirty) {
        updateCullingBox();
        m_cullingBoxDirty = false;
    }
    return m_cullingBox;
}

const std::vector<OctreeNode*>& Octant::getOctreeNodes() const {
    return m_octreeNodes;
}

bool Octant::hasChildren() const {
    return m_numChildren > 0;
}

Octant* Octant::getChild(size_t index) const {
    return (index < NUM_OCTANTS) ? m_children[index] : nullptr;
}

Octant* Octant::getParent() const {
    return m_parent;
}

unsigned char Octant::getChildIndex(const Vector3f& position) const {
    unsigned char index = 0;
    if (position[0] >= m_center[0]) index |= 1;
    if (position[1] >= m_center[1]) index |= 2;
    if (position[2] >= m_center[2]) index |= 4;
    return index;
}

bool Octant::fitBoundingBox(const BoundingBox& box, const Vector3f& boxSize) const {
    if (m_level <= 1 || boxSize[0] >= m_halfSize[0] || boxSize[1] >= m_halfSize[1] || boxSize[2] >= m_halfSize[2]) {
        return true;
    }else {
        Vector3f quarterSize = 0.5f * m_halfSize;
        if (box.min[0] <= m_fittingBox.min[0] + quarterSize[0] || box.max[0] >= m_fittingBox.max[0] - quarterSize[0] ||
            box.min[1] <= m_fittingBox.min[1] + quarterSize[1] || box.max[1] >= m_fittingBox.max[1] - quarterSize[1] ||
            box.min[2] <= m_fittingBox.min[2] + quarterSize[2] || box.max[2] >= m_fittingBox.max[2] - quarterSize[2])
            return true;
    }
    return false;
}

void Octant::markCullingBoxDirty(bool force) const {
    if (!m_cullingBoxDirty || force) {
        m_cullingBoxDirty = true;
        if (m_parent) {
            m_parent->markCullingBoxDirty(force);
        }
    }
}

void Octant::updateCullingBox() const {
    if (m_octreeNodes.empty() && m_numChildren == 0) {
        m_cullingBox = BoundingBox(m_center - m_halfSize, m_center + m_halfSize);
        return;
    }

    bool first = true;
    for (const OctreeNode* node : m_octreeNodes) {
        if (first) {
            m_cullingBox = node->getWorldBoundingBox();
            first = false;
        }
        else {
            m_cullingBox.merge(node->getWorldBoundingBox());
        }
    }

    if (m_numChildren > 0) {
        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (m_children[i]) {
                if (first) {
                    m_cullingBox = m_children[i]->getCullingBox();
                    first = false;
                }else {
                    m_cullingBox.merge(m_children[i]->getCullingBox());
                }
            }
        }
    }
}

void Octant::OnOcclusionQueryResult(bool visible) {
    m_occlusionQueryPending = false;
    if (m_visibility != VIS_OUTSIDE_FRUSTUM) {
        setVisibility(visible ? VIS_VISIBLE : VIS_OCCLUDED, true);
    }
}

OctantVisibility Octant::getVisibility() const {
    return m_visibility;
}

void Octant::setOcclusionQueryPending(bool pending) {
    m_occlusionQueryPending = pending;
}

bool Octant::hasOccluders() const {
    return m_numOccluders > 0;
}

unsigned char Octant::getLevel() const {
    return m_level;
}

void Octant::pushVisibilityToChildren(Octant* octant, OctantVisibility newVisibility) {
    for (size_t i = 0; i < NUM_OCTANTS; ++i) {
        if (Octant* child = octant->m_children[i]) {
            child->m_visibility = newVisibility;
            if (child->m_numChildren > 0) {
                pushVisibilityToChildren(child, newVisibility);
            }
        }
    }
}

void Octant::setVisibility(OctantVisibility newVisibility, bool pushToChildren) {
    if (newVisibility == VIS_VISIBLE && m_visibility <= VIS_OCCLUDED_UNKNOWN) {
        newVisibility = VIS_VISIBLE_UNKNOWN;
        m_occlusionQueryTimer = 0.0f;
    }

    m_visibility = newVisibility;

    if (pushToChildren && m_numChildren > 0) {
        pushVisibilityToChildren(this, newVisibility);
    }
}

bool Octant::checkNewOcclusionQuery(float dt) {
    if (m_occlusionQueryPending)
        return false;

    if (m_visibility != VIS_OCCLUDED) {
        m_occlusionQueryTimer += dt;
        if (m_occlusionQueryTimer >= OCCLUSION_QUERY_INTERVAL) {
            m_occlusionQueryTimer = -OCCLUSION_QUERY_INTERVAL * 0.5f * (static_cast<float>(rand()) / RAND_MAX);
            return true;
        }
        return false;
    }
    return true;
}

Octree::Octree(const Camera& camera, const Frustum& frustum, const float& dt) :
    m_threadedUpdate(true),
    workQueue(WorkQueue::Get()),
    frustum(frustum),
    camera(camera),
    m_dt(dt),
    m_frameNumber(0),
    m_useCulling(true),
    m_occlusionCulling(false),
    m_wasOlusionCulling(false),
    m_numPendingBatchTasks{ 0 } {

    m_root.Initialize(nullptr, BoundingBox(-DEFAULT_OCTREE_SIZE, DEFAULT_OCTREE_SIZE), DEFAULT_OCTREE_LEVELS, 0);

    m_reinsertTasks.push_back(new ReinsertDrawablesTask(this, &Octree::checkReinsertWork));
    m_reinsertQueues = new std::vector<OctreeNode*>[workQueue->getNumThreads()];

    m_octantResults = new ThreadOctantResult[NUM_OCTANT_TASKS];

    for (size_t i = 0; i < NUM_OCTANTS + 1; ++i) {
        m_collectOctantsTasks[i] = new CollectOctantsTask(this, &Octree::collectOctantsWork);
        m_collectOctantsTasks[i]->resultIdx = i;
    }
}

Octree::~Octree() {
    for (auto it = m_updateQueue.begin(); it != m_updateQueue.end(); ++it) {
        OctreeNode* drawable = *it;
        if (drawable) {
            drawable->m_octant = nullptr;
            drawable->m_reinsertQueued = false;
        }
    }

    deleteChildOctants(&m_root, true);

    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
        for (CollectBatchesTask* task : m_octantResults[i].collectBatchesTasks) {
            delete task;
        }
        m_octantResults[i].collectBatchesTasks.clear();
    }

    delete[] m_octantResults;
    delete[] m_reinsertQueues;

    for (size_t i = 0; i < NUM_OCTANTS + 1; ++i) {
        delete m_collectOctantsTasks[i];
        m_collectOctantsTasks[i] = nullptr;
    }

    for (size_t i = 0; i < m_reinsertTasks.size(); ++i) {
        delete m_reinsertTasks[i];
        m_reinsertTasks[i] = nullptr;
    }
    m_wgpOcclusionCulling.shutdown();
    m_wgpOccluderDepth.markForDelete();
}

void Octree::update() {
    if (m_updateQueue.size()) {
        setThreadedUpdate(true);
        size_t nodesPerTask = std::max(MIN_THREADED_UPDATE, m_updateQueue.size() / workQueue->getNumThreads() / 4);
        size_t taskIdx = 0;

        for (size_t start = 0; start < m_updateQueue.size(); start += nodesPerTask) {
            size_t end = start + nodesPerTask;
            if (end > m_updateQueue.size())
                end = m_updateQueue.size();

            if (m_reinsertTasks.size() <= taskIdx)
                m_reinsertTasks.push_back(new ReinsertDrawablesTask(this, &Octree::checkReinsertWork));
            m_reinsertTasks[taskIdx]->start = &m_updateQueue[0] + start;
            m_reinsertTasks[taskIdx]->end = &m_updateQueue[0] + end;
            ++taskIdx;
        }

        m_numPendingReinsertionTasks.store((int)taskIdx);
        workQueue->queueTasks(taskIdx, reinterpret_cast<Task**>(&m_reinsertTasks[0]));
    }
    else
        m_numPendingReinsertionTasks.store(0);
}

void Octree::checkReinsertWork(Task* task, unsigned threadIndex) {
    auto* reinsertTask = static_cast<ReinsertDrawablesTask*>(task);
    auto& localQueue = m_reinsertQueues[threadIndex];

    for (OctreeNode** ptr = reinsertTask->start; ptr != reinsertTask->end; ++ptr) {
        OctreeNode* node = *ptr;
        if (!node) continue;

        node->m_reinsertQueued = false;
        const BoundingBox& box = node->getWorldBoundingBox();
        Octant* oldOctant = node->getOctant();

        if (!oldOctant || !oldOctant->fitBoundingBox(box, box.getSize())) {
            localQueue.push_back(node);
        }
    }
    m_numPendingReinsertionTasks.fetch_add(-1);
}

void Octree::updateOctree() {
    updateFrameNumber();

    m_rootLevelOctants.clear();
    m_opaqueBatches.clear();
    m_occlusionQueries.clear();

    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i)
        m_octantResults[i].Clear();

    size_t numThreads = workQueue ? workQueue->getNumThreads() : 1;
   
    update();
    finishUpdate();

    setThreadedUpdate(numThreads > 1);

    Octant& rootOctant = m_root;
    if (!rootOctant.getOctreeNodes().empty()) {
        m_rootLevelOctants.push_back(&rootOctant);
    }

    for (size_t i = 0; i < NUM_OCTANTS; ++i) {
        if (Octant* child = rootOctant.getChild(i))
            m_rootLevelOctants.push_back(child);
    }

    if (m_rootLevelOctants.empty()) {
        setThreadedUpdate(false);
        return;
    }

    m_numPendingBatchTasks.store(static_cast<int>(m_rootLevelOctants.size()));

    for (size_t i = 0; i < m_rootLevelOctants.size(); ++i) {
        m_collectOctantsTasks[i]->startOctant = m_rootLevelOctants[i];
        m_collectOctantsTasks[i]->resultIdx = i;
    }

    workQueue->queueTasks(m_rootLevelOctants.size(), reinterpret_cast<Task**>(&m_collectOctantsTasks[0]));

    while (m_numPendingBatchTasks.load() > 0) {
        if (!workQueue->tryComplete()) {
            std::this_thread::yield();
        }
    }

    if (m_occlusionCulling) {
        for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
            auto& threadQueries = m_octantResults[i].occlusionQueries;
            m_occlusionQueries.insert(
                m_occlusionQueries.end(),
                threadQueries.begin(),
                threadQueries.end()
            );
        }
        if (m_occlusionQueries.size() > 1024) {
            std::sort(m_occlusionQueries.begin(), m_occlusionQueries.end(), [](const Octant* a, const Octant* b) {
                return a->getLevel() > b->getLevel();
                });
        }
    }

    size_t totalBatches = 0;
    for (size_t i = 0; i < m_rootLevelOctants.size(); ++i) {
        size_t numTasks = m_octantResults[i].batchTaskIdx + (m_octantResults[i].drawableAcc > 0 ? 1 : 0);
        for (size_t t = 0; t < numTasks; ++t) {
            totalBatches += m_octantResults[i].collectBatchesTasks[t]->batches.size();
        }
    }
    m_opaqueBatches.m_batches.reserve(totalBatches);

    for (size_t i = 0; i < m_rootLevelOctants.size(); ++i) {
        size_t numTasks = m_octantResults[i].batchTaskIdx + (m_octantResults[i].drawableAcc > 0 ? 1 : 0);
        for (size_t t = 0; t < numTasks; ++t) {
            const auto& taskBatches = m_octantResults[i].collectBatchesTasks[t]->batches;
            m_opaqueBatches.m_batches.insert(
                m_opaqueBatches.m_batches.end(),
                taskBatches.begin(),
                taskBatches.end()
            );
        }
    }

    m_opaqueBatches.sort(SORT_STATE);
    workQueue->complete();
    setThreadedUpdate(false);
}

void Octree::collectBatchesWork(Task* _task, unsigned) {
    CollectBatchesTask* task = static_cast<CollectBatchesTask*>(_task);
    task->batches.clear();

    for (const auto& [octant, planeMask] : task->octants) {
        const std::vector<OctreeNode*>& drawables = octant->getOctreeNodes();
        for (OctreeNode* drawable : drawables) {
            const BoundingBox& box = drawable->getWorldBoundingBox();
            if (planeMask == 0 ||
                (frustum.isInsideMasked(box, planeMask) != 0xff &&
                    frustum.isInsideSAT(box, frustum.m_frustumSATData) != BoundingBox::OUTSIDE)) {

                drawable->setLastFrameNumber(m_frameNumber);

                Batch newBatch;
                newBatch.sortKey = drawable->getSortKey();
                newBatch.octreeNode = drawable;
                task->batches.push_back(newBatch);
            }
        }
    }

    m_numPendingBatchTasks.fetch_add(-1);
}

void Octree::collectOctantsWork(Task* task_, unsigned) {
    CollectOctantsTask* task = static_cast<CollectOctantsTask*>(task_);

    Octant* octant = task->startOctant;
    ThreadOctantResult& result = m_octantResults[task->resultIdx];

    collectOctants(octant, result);
    if (result.drawableAcc) {
        if (result.collectBatchesTasks.size() <= result.batchTaskIdx)
            result.collectBatchesTasks.push_back(new CollectBatchesTask(this, &Octree::collectBatchesWork));

        CollectBatchesTask* batchTask = result.collectBatchesTasks[result.batchTaskIdx];
        batchTask->octants.clear();
        batchTask->octants.insert(batchTask->octants.end(), result.octants.begin() + result.taskOctantIdx, result.octants.end());
        m_numPendingBatchTasks.fetch_add(1);
        workQueue->queueTask(batchTask);
    }

    m_numPendingBatchTasks.fetch_add(-1);
}

void Octree::addOcclusionQuery(Octant* octant, ThreadOctantResult& result, unsigned char planeMask) {
    if (octant == &m_root) {
        return;
    }

    if (octant->getCullingBox().isInside(camera.getPosition()) != BoundingBox::OUTSIDE) {
        octant->OnOcclusionQueryResult(true);
        return;
    }

    if (octant->checkNewOcclusionQuery(m_dt)) {
        result.occlusionQueries.push_back(octant);
    }
}

const std::vector<Octant*>& Octree::getPendingOcclusionQueries() const { 
    return m_occlusionQueries;
}

void Octree::collectOctants(Octant* octant, ThreadOctantResult& result, unsigned char planeMask) {
    const BoundingBox& octantBox = octant->getCullingBox();

    if (planeMask) {
        planeMask = m_useCulling ? frustum.isInsideMasked(octantBox, planeMask) : 0x00;

        if (planeMask == 0xff) {
            if (m_occlusionCulling && octant->getVisibility() != VIS_OUTSIDE_FRUSTUM)
                octant->setVisibility(VIS_OUTSIDE_FRUSTUM, true);
            return;
        }
    }

    if (m_occlusionCulling) {
        if (octant->hasOccluders()) {
            octant->setVisibility(VIS_VISIBLE, false);
        }else {
            if (octant->getVisibility() == VIS_OUTSIDE_FRUSTUM)
                octant->setVisibility(VIS_VISIBLE_UNKNOWN, false);

            switch (octant->getVisibility()) {

            case VIS_OCCLUDED:
                addOcclusionQuery(octant, result, planeMask);
                return;
            case VIS_OCCLUDED_UNKNOWN:
                addOcclusionQuery(octant, result, planeMask);
                if (octant != &m_root && octant->hasChildren()) {
                    for (size_t i = 0; i < NUM_OCTANTS; ++i) {
                        if (octant->getChild(i))
                            collectOctants(octant->getChild(i), result, planeMask);
                    }
                }
                return;
            case VIS_VISIBLE_UNKNOWN:
                addOcclusionQuery(octant, result, planeMask);
                break;
            case VIS_VISIBLE:
                Octant* parent = octant->getParent();
                if (octant->m_level <= 4 || octant->getOctreeNodes().size() > 0 || (parent && parent->getVisibility() != VIS_VISIBLE)) {
                    addOcclusionQuery(octant, result, planeMask);
                }
                break;
            }
        }
    } else {
        if (octant->getVisibility() != VIS_VISIBLE_UNKNOWN)
            octant->setVisibility(VIS_VISIBLE_UNKNOWN, false);
    }

    if (!octant->getOctreeNodes().empty()) {
        result.octants.emplace_back(octant, planeMask);
        result.drawableAcc += octant->getOctreeNodes().size();
        if (result.drawableAcc >= NODES_PER_BATCH_TASK) {
            if (result.collectBatchesTasks.size() <= result.batchTaskIdx)
                result.collectBatchesTasks.push_back(new CollectBatchesTask(this, &Octree::collectBatchesWork));

            CollectBatchesTask* batchTask = result.collectBatchesTasks[result.batchTaskIdx];
            batchTask->octants.clear();
            batchTask->octants.insert(batchTask->octants.end(), result.octants.begin() + result.taskOctantIdx, result.octants.end());

            result.drawableAcc = 0;
            result.taskOctantIdx = result.octants.size();
            ++result.batchTaskIdx;

            m_numPendingBatchTasks.fetch_add(1);
            workQueue->queueTask(batchTask);
        }
    }

    if (octant != &m_root && octant->hasChildren()) {
        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (Octant* child = octant->getChild(i)) {
                collectOctants(child, result, planeMask);
            }
        }
    }
}

void Octree::OnRenderAABB(const Vector4f& color) {
    std::vector<Octant*> stack = { &m_root };
    while (!stack.empty()) {
        Octant* current = stack.back();
        stack.pop_back();
        current->OnRenderAABB(color);

        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (Octant* child = current->getChild(i)) {
                stack.push_back(child);
            }
        }
    }
}

void Octree::OnDebug(unsigned int flags) const {
    if (flags == OCTREE_DEBUG_NONE)
        return;

    if (flags & OCTREE_DEBUG_NODES) {
        for (const Batch& batch : m_opaqueBatches.m_batches) {
            if (batch.octreeNode) {
                batch.octreeNode->OnRenderAABB({ 0.0f, 1.0f, 0.0f, 1.0f });
            }
        }
    }

    if (flags & (OCTREE_DEBUG_OCTANTS | OCTREE_DEBUG_VISIBILITY)) {
        std::vector<const Octant*> stack = { &m_root };
        while (!stack.empty()) {
            const Octant* octant = stack.back();
            stack.pop_back();

            bool isLeafWithNodes = !octant->getOctreeNodes().empty();
            bool shouldDraw = (flags & OCTREE_DEBUG_LEAF_ONLY) ? isLeafWithNodes : (octant != &m_root);

            if (shouldDraw) {
                if (flags & OCTREE_DEBUG_VISIBILITY) {
                    Vector4f col = { 0.0f, 1.0f, 0.0f, 1.0f };
                    if (octant->getVisibility() == VIS_OCCLUDED)
                        col = { 1.0f, 0.0f, 0.0f, 1.0f };
                    else if (octant->getVisibility() == VIS_OCCLUDED_UNKNOWN)
                        col = { 1.0f, 0.5f, 0.0f, 1.0f };
                    else if (octant->getVisibility() == VIS_VISIBLE_UNKNOWN)
                        col = { 1.0f, 1.0f, 0.0f, 1.0f };
                    else if (octant->getVisibility() == VIS_OUTSIDE_FRUSTUM)
                        col = { 0.4f, 0.4f, 0.4f, 1.0f };

                    octant->OnRenderAABB(col);
                }else if (octant->getVisibility() >= VIS_VISIBLE_UNKNOWN) {
                    octant->OnRenderAABB({ 1.0f, 0.0f, 0.0f, 1.0f });
                }
            }

            for (size_t i = 0; i < NUM_OCTANTS; ++i) {
                if (const Octant* child = octant->getChild(i)) {
                    stack.push_back(child);
                }
            }
        }
    }
}

void Octree::finishUpdate() {
    while (m_numPendingReinsertionTasks.load() > 0)
        workQueue->tryComplete();

    setThreadedUpdate(false);

    for (size_t i = 0; i < workQueue->getNumThreads(); ++i)
        reinsertDrawables(m_reinsertQueues[i]);

    m_updateQueue.clear();  
}

void Octree::resize(const BoundingBox& boundingBox, int numLevels) {
    std::vector<OctreeNode*> existingNodes;
    collectDrawables(existingNodes, &m_root);

    deleteChildOctants(&m_root, false);
    m_root.m_octreeNodes.clear();

    m_worldBoundingBox = boundingBox;
    m_root.Initialize(nullptr, boundingBox, (unsigned char)std::clamp(numLevels, 1, MAX_OCTREE_LEVELS), 0);

    for (OctreeNode* node : existingNodes) {
        node->m_octant = nullptr;
        queueUpdate(node);
    }
}

void Octree::setThreadedUpdate(bool threadedUpdate) {
    m_threadedUpdate = threadedUpdate;
}

bool Octree::getThreadedUpdate() const {
    return m_threadedUpdate;
}

void Octree::setUseCulling(bool useCulling) {
    m_useCulling = useCulling;
    updateEffectiveOcclusionState();
}

void Octree::setUseOcclusionCulling(bool useOcclusion) {
    m_wasOlusionCulling = useOcclusion;
    updateEffectiveOcclusionState();
}

void Octree::updateEffectiveOcclusionState() {
    bool effectiveState = m_useCulling && m_wasOlusionCulling;
    if (m_occlusionCulling != effectiveState) {
        m_occlusionCulling = effectiveState;
        if (!m_occlusionCulling) {
            m_wgpOcclusionCulling.reset();
        }
    }
}

Octant* Octree::getRoot() const {
    return const_cast<Octant*>(&m_root);
}

const std::vector<Octant*>& Octree::getRootLevelOctants() const {
    return m_rootLevelOctants;
}

const Octree::ThreadOctantResult* Octree::getOctantResults() const {
    return m_octantResults;
}

const BatchQueue& Octree::getOpaqueBatches() const {
    return m_opaqueBatches;
}

void Octree::updateFrameNumber() {
    ++m_frameNumber;
    if (m_frameNumber == 0) {
        m_frameNumber = 1;
    }
}

void Octree::queueUpdate(OctreeNode* drawable) {

    if (drawable->m_octant) {
        drawable->m_octant->markCullingBoxDirty();
    }

    if (!m_threadedUpdate) {
        m_updateQueue.push_back(drawable);
        drawable->m_reinsertQueued = true;
    }else {
        const BoundingBox& box = drawable->getWorldBoundingBox();
        Octant* oldOctant = drawable->getOctant();
        if (!oldOctant || oldOctant->m_fittingBox.isInside(box) != BoundingBox::INSIDE) {
            m_reinsertQueues[WorkQueue::GetThreadIndex()].push_back(drawable);
            drawable->m_reinsertQueued = true;
        }
    }
}

void Octree::removeDrawable(OctreeNode* drawable) {
    if (!drawable)
        return;

    removeDrawable(drawable, drawable->getOctant());
    if (drawable->m_reinsertQueued) {
        removeDrawableFromQueue(drawable, m_updateQueue);
        for (size_t i = 0; i < workQueue->getNumThreads(); ++i)
            removeDrawableFromQueue(drawable, m_reinsertQueues[i]);

        drawable->m_reinsertQueued = false;
    }
    drawable->m_octant = nullptr;
}

void Octree::removeDrawableFromQueue(OctreeNode* drawable, std::vector<OctreeNode*>& drawables) {
    for (auto it = drawables.begin(); it != drawables.end(); ++it) {
        if ((*it) == drawable) {
            *it = nullptr;
            break;
        }
    }
}

void Octree::reinsertDrawables(std::vector<OctreeNode*>& drawables) {
    for (auto it = drawables.begin(); it != drawables.end(); ++it) {
        OctreeNode* drawable = *it;
        if (!drawable) continue;

        const BoundingBox& box = drawable->getWorldBoundingBox();
        Octant* oldOctant = drawable->getOctant();
        Octant* newOctant = &m_root;
        Vector3f boxSize = box.getSize();

        for (;;) {
            bool insertHere = (newOctant == &m_root) ?
                (newOctant->m_fittingBox.isInside(box) != BoundingBox::INSIDE || newOctant->fitBoundingBox(box, boxSize)) :
                newOctant->fitBoundingBox(box, boxSize);



            if (insertHere) {
                if (newOctant != oldOctant) {
                    addDrawable(drawable, newOctant);
                    if (oldOctant) {
                        removeDrawable(drawable, oldOctant);
                    }
                }
                break;
            }else {
                Vector3f center = box.getCenter();
                newOctant = createChildOctant(newOctant, newOctant->getChildIndex(center));
            }
        }
        drawable->m_reinsertQueued = false;
    }

    drawables.clear();
}

void Octree::addDrawable(OctreeNode* drawable, Octant* octant) {
    if (!octant)
        return;

    if (drawable->isOccluder()) {
        for (Octant* curr = octant; curr != nullptr; curr = curr->getParent()) {
            ++curr->m_numOccluders;
        }
    }

    octant->m_octreeNodes.push_back(drawable);
    octant->markCullingBoxDirty(true);
    drawable->m_octant = octant;
}

void Octree::removeDrawable(OctreeNode* drawable, Octant* octant) {
    if (!octant)
        return;

    if (drawable->isOccluder()) {
        for (Octant* curr = octant; curr != nullptr; curr = curr->getParent()) {
            if (curr->m_numOccluders > 0)
                --curr->m_numOccluders;
        }
    }

    octant->markCullingBoxDirty();

    for (auto it = octant->m_octreeNodes.begin(); it != octant->m_octreeNodes.end(); ++it){
        if ((*it) == drawable){
            octant->m_octreeNodes.erase(it);

            while (!octant->m_octreeNodes.size() && !octant->m_numChildren && octant->m_parent){
                Octant* parentOctant = octant->m_parent;
                deleteChildOctant(parentOctant, octant->m_childIndex);
                octant = parentOctant;
            }
            return;
        }
    }
}

Octant* Octree::createChildOctant(Octant* octant, unsigned char index) {
    if (octant->m_children[index])
        return octant->m_children[index];

    Vector3f newMin = octant->m_fittingBox.min + octant->m_halfSize;
    Vector3f newMax = octant->m_fittingBox.max - octant->m_halfSize;
    const Vector3f& oldCenter = octant->m_center;

    if (index & 1)
        newMin[0] = oldCenter[0];
    else
        newMax[0] = oldCenter[0];

    if (index & 2)
        newMin[1] = oldCenter[1];
    else
        newMax[1] = oldCenter[1];

    if (index & 4)
        newMin[2] = oldCenter[2];
    else
        newMax[2] = oldCenter[2];

    Octant* child = new Octant();
    child->Initialize(octant, BoundingBox(newMin, newMax), octant->m_level - 1, index);
    octant->m_children[index] = child;
    ++octant->m_numChildren;

    return child;
}

void Octree::deleteChildOctant(Octant* octant, unsigned char index) {
    delete octant->m_children[index];
    octant->m_children[index] = nullptr;
    --octant->m_numChildren;
}

void Octree::deleteChildOctants(Octant* octant, bool deletingOctree) {
    for (auto it = octant->m_octreeNodes.begin(); it != octant->m_octreeNodes.end(); ++it) {
        OctreeNode* drawable = *it;
        drawable->m_octant = nullptr;
        drawable->m_reinsertQueued = false;
        if (deletingOctree)
            drawable->m_octree = nullptr;
    }
    octant->m_octreeNodes.clear();

    if (octant->m_numChildren) {
        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (octant->m_children[i]) {
                deleteChildOctants(octant->m_children[i], deletingOctree);
                delete octant->m_children[i];
                octant->m_children[i] = nullptr;
            }
        }
        octant->m_numChildren = 0;
    }
}

void Octree::collectDrawables(std::vector<OctreeNode*>& result, Octant* octant) const {
    result.insert(result.end(), octant->m_octreeNodes.begin(), octant->m_octreeNodes.end());

    if (octant->m_numChildren) {
        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (octant->m_children[i])
                collectDrawables(result, octant->m_children[i]);
        }
    }
}

void Octree::ThreadOctantResult::Clear() {
    drawableAcc = 0;
    taskOctantIdx = 0;
    batchTaskIdx = 0;
    octants.clear();
    occlusionQueries.clear();
}

void Octree::initOcclusion(WGPUDevice device, uint32_t width, uint32_t height, WGPUTextureFormat depthFormat) {
    m_wgpOccluderDepth.createEmpty(width, height, 1u, WGPUTextureUsage_TextureBinding | WGPUTextureUsage_RenderAttachment, depthFormat);
    m_wgpOcclusionCulling.init(device, depthFormat);
}

void Octree::resizeOcclusion(uint32_t width, uint32_t height) {
    if (width > 0 && height > 0) {
        m_wgpOccluderDepth.resize(width, height);
    }
}

void Octree::encodeOcclusionQueries(WGPUCommandEncoder commandEncoder, WGPUQueue queue, const float* viewProjection) {
    if (!m_occlusionCulling || m_occlusionQueries.empty())
        return;

    const size_t queryCount = std::min<size_t>(m_occlusionQueries.size(), WgpOcclusionCulling::MAX_QUERIES);
    std::vector<WgpOcclusionCulling::QueryItem> queryItems;
    queryItems.reserve(queryCount);

    for (size_t i = 0; i < queryCount; ++i) {
        Octant* octant = m_occlusionQueries[i];
        const BoundingBox& box = octant->getCullingBox();
        queryItems.push_back({ octant, box.getCenter(), box.getSize() });
    }

    if (m_wgpOcclusionCulling.encodeQueries(
        commandEncoder,
        queue,
        m_wgpOccluderDepth.getTextureView(),
        viewProjection,
        queryItems)) {
        for (const auto& item : queryItems) {
            static_cast<Octant*>(item.userData)->setOcclusionQueryPending(true);
        }
    }
}

void Octree::OnPostDraw() {
    m_wgpOcclusionCulling.OnPostDraw();
    if (m_occlusionCulling) {
        m_wgpOcclusionCulling.processResults([](void* userData, bool visible) {
            if (Octant* octant = static_cast<Octant*>(userData)) {
                octant->OnOcclusionQueryResult(visible);
            }
        });
    }
}

WgpTexture& Octree::getOccluderDepth() { 
    return m_wgpOccluderDepth; 
}