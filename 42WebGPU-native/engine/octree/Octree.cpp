#include <WebGPU/WgpDebugRenderer.h>
#include "Octree.h"

Octant::Octant()
    : m_parent(nullptr), m_numChildren(0), m_level(0), m_childIndex(0),
    m_cullingBoxDirty(true), m_drawDebug(true) {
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
}

void Octant::OnRenderAABB(const Vector4f& color) {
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
    if (!m_parent)
        return true;

    if (boxSize[0] > m_halfSize[0] || boxSize[1] > m_halfSize[1] || boxSize[2] > m_halfSize[2])
        return false;

    Vector3f quarterSize = m_halfSize * 0.5f;
    if (box.min[0] <= m_fittingBox.min[0] + quarterSize[0] || box.max[0] >= m_fittingBox.max[0] - quarterSize[0] ||
        box.min[1] <= m_fittingBox.min[1] + quarterSize[1] || box.max[1] >= m_fittingBox.max[1] - quarterSize[1] ||
        box.min[2] <= m_fittingBox.min[2] + quarterSize[2] || box.max[2] >= m_fittingBox.max[2] - quarterSize[2]) {
        return false;
    }

    return true;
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
    m_cullingBox = BoundingBox(m_center - m_halfSize, m_center + m_halfSize);
    for (const OctreeNode* node : m_octreeNodes) {
        m_cullingBox.merge(node->getWorldBoundingBox());
    }

    if (m_numChildren > 0) {
        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (m_children[i]) {
                m_cullingBox.merge(m_children[i]->getCullingBox());
            }
        }
    }
}

Octree::Octree(const Camera& camera, const Frustum& frustum, const float& dt)
    : camera(camera), frustum(frustum), m_dt(dt),
    m_threadedUpdate(true), m_frameNumber(0), m_useCulling(true) {

    workQueue = WorkQueue::Get();
    m_octantResults = new ThreadOctantResult[NUM_OCTANT_TASKS];
    m_reinsertQueues = new std::vector<OctreeNode*>[workQueue ? workQueue->getNumThreads() : 1];

    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
        m_collectOctantsTasks[i] = new CollectOctantsTask(this, &Octree::collectOctantsWork);
    }
    m_numPendingReinsertionTasks.store(0);
    resize(BoundingBox({ -1000.0f, -1000.0f, -1000.0f }, { 1000.0f, 1000.0f, 1000.0f }), 8);
}

Octree::~Octree() {
    deleteChildOctants(&m_root, true);
    delete[] m_octantResults;
    delete[] m_reinsertQueues;

    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
        delete m_collectOctantsTasks[i];
    }
    for (auto* task : m_reinsertTasks) {
        delete task;
    }
}

/*void Octree::update() {
    if (m_updateQueue.empty())
        return;

    if (m_threadedUpdate && workQueue && workQueue->getNumThreads() > 1) {
        size_t numThreads = workQueue->getNumThreads();
        size_t batchSize = (m_updateQueue.size() + numThreads - 1) / numThreads;
        std::vector<Task*> tasks;

        for (size_t i = 0; i < numThreads; ++i) {
            size_t startIdx = i * batchSize;
            if (startIdx >= m_updateQueue.size()) break;
            size_t endIdx = std::min(startIdx + batchSize, m_updateQueue.size());

            if (i >= m_reinsertTasks.size()) {
                m_reinsertTasks.push_back(new ReinsertDrawablesTask(this, &Octree::checkReinsertWork));
            }
            m_reinsertTasks[i]->start = &m_updateQueue[startIdx];
            m_reinsertTasks[i]->end = &m_updateQueue[endIdx - 1] + 1;
            tasks.push_back(m_reinsertTasks[i]);
        }

        if (!tasks.empty()) {
            workQueue->queueTasks(tasks.size(), tasks.data());
            workQueue->complete();
        }

        for (size_t i = 0; i < numThreads; ++i) {
            if (!m_reinsertQueues[i].empty()) {
                reinsertDrawables(m_reinsertQueues[i]);
                m_reinsertQueues[i].clear();
            }
        }
    }else {
        reinsertDrawables(m_updateQueue);
    }

    m_updateQueue.clear();
}*/

void Octree::update() {
    if (m_updateQueue.empty())
        return;

    if (m_threadedUpdate && workQueue && workQueue->getNumThreads() > 1) {
        size_t numThreads = workQueue->getNumThreads();
        size_t batchSize = (m_updateQueue.size() + numThreads - 1) / numThreads;
        std::vector<Task*> tasks;

        for (size_t i = 0; i < numThreads; ++i) {
            size_t startIdx = i * batchSize;
            if (startIdx >= m_updateQueue.size()) break;
            size_t endIdx = std::min(startIdx + batchSize, m_updateQueue.size());

            if (i >= m_reinsertTasks.size()) {
                m_reinsertTasks.push_back(new ReinsertDrawablesTask(this, &Octree::checkReinsertWork));
            }
            m_reinsertTasks[i]->start = &m_updateQueue[startIdx];
            m_reinsertTasks[i]->end = &m_updateQueue[endIdx - 1] + 1;
            tasks.push_back(m_reinsertTasks[i]);
        }

        m_numPendingReinsertionTasks.store(static_cast<int>(tasks.size()));
        workQueue->queueTasks(tasks.size(), tasks.data());
    }else {
        reinsertDrawables(m_updateQueue);
        m_updateQueue.clear();
    }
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
    m_opaqueBatches.clear();

    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
        m_octantResults[i].Clear();
    }

    if (!m_root.hasChildren() && m_root.getOctreeNodes().empty())
        return;

    std::vector<Task*> tasks;
    m_collectOctantsTasks[0]->startOctant = &m_root;
    m_collectOctantsTasks[0]->resultIdx = 0;
    tasks.push_back(m_collectOctantsTasks[0]);

    for (size_t i = 0; i < NUM_OCTANTS; ++i) {
        if (Octant* child = m_root.getChild(i)) {
            m_collectOctantsTasks[i + 1]->startOctant = child;
            m_collectOctantsTasks[i + 1]->resultIdx = i + 1;
            tasks.push_back(m_collectOctantsTasks[i + 1]);
        }
    }

    if (m_threadedUpdate && workQueue) {
        workQueue->queueTasks(tasks.size(), tasks.data());
        workQueue->complete();
    }else {
        for (Task* t : tasks) {
            t->Complete(0);
        }
    }

    size_t totalBatches = 0;
    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
        totalBatches += m_octantResults[i].opaqueBatches.getSize();
    }
    m_opaqueBatches.m_batches.reserve(totalBatches);

    for (size_t i = 0; i < NUM_OCTANT_TASKS; ++i) {
        auto& threadBatches = m_octantResults[i].opaqueBatches.m_batches;
        m_opaqueBatches.m_batches.insert(
            m_opaqueBatches.m_batches.end(),
            threadBatches.begin(),
            threadBatches.end()
        );
    }

    m_opaqueBatches.sort(SORT_STATE);
}

void Octree::collectOctantsWork(Task* task, unsigned threadIndex) {
    auto* collectTask = static_cast<CollectOctantsTask*>(task);
    Octant* startOctant = collectTask->startOctant;
    ThreadOctantResult& result = m_octantResults[collectTask->resultIdx];

    if (startOctant == &m_root) {
        unsigned char planeMask = m_useCulling ? frustum.isInsideMasked(m_root.getCullingBox(), 0x3f) : 0x00;
        if (planeMask != 0xff && !m_root.getOctreeNodes().empty()) {
            result.octants.emplace_back(&m_root, planeMask);
        }
    }else {
        collectOctants(startOctant, result, 0x3f);
    }

    for (const auto& [octant, planeMask] : result.octants) {
        for (OctreeNode* node : octant->getOctreeNodes()) {
            const BoundingBox& box = node->getWorldBoundingBox();
            if (planeMask == 0 ||
                (frustum.isInsideMasked(box, planeMask) != 0xff &&
                    frustum.isInsideSAT(box, frustum.m_frustumSATData) != BoundingBox::OUTSIDE)) {

                Batch batch;
                batch.sortKey = node->getSortKey();
                batch.octreeNode = node;
                result.opaqueBatches.m_batches.push_back(batch);
            }
        }
    }
}

void Octree::collectOctants(Octant* octant, ThreadOctantResult& result, unsigned char planeMask) {
    if (m_useCulling && planeMask != 0x00) {
        planeMask = frustum.isInsideMasked(octant->getCullingBox(), planeMask);
        if (planeMask == 0xff)
            return;

        if (planeMask != 0x00 && frustum.isInsideSAT(octant->getCullingBox(), frustum.m_frustumSATData) == BoundingBox::OUTSIDE) {
            return;
        }
    }

    if (!octant->getOctreeNodes().empty()) {
        result.octants.emplace_back(octant, planeMask);
    }

    if (octant->hasChildren()) {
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

void Octree::finishUpdate() {
    if (m_updateQueue.empty())
        return;

    while (m_numPendingReinsertionTasks.load() > 0) {
        if (!workQueue->tryComplete()) {
            std::this_thread::yield();
        }
    }

    size_t numThreads = workQueue ? workQueue->getNumThreads() : 1;
    for (size_t i = 0; i < numThreads; ++i) {
        if (!m_reinsertQueues[i].empty()) {
            reinsertDrawables(m_reinsertQueues[i]);
            m_reinsertQueues[i].clear();
        }
    }

    m_updateQueue.clear();
}

void Octree::resize(const BoundingBox& boundingBox, int numLevels) {
    // Vorhandene Nodes sichern, falls der Baum neu aufgebaut wird
    std::vector<OctreeNode*> existingNodes;
    collectDrawables(existingNodes, &m_root);

    deleteChildOctants(&m_root, false);
    m_root.m_octreeNodes.clear();

    m_worldBoundingBox = boundingBox;
    m_root.Initialize(nullptr, boundingBox, static_cast<unsigned char>(numLevels), 0);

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
    if (drawable && !drawable->m_reinsertQueued) {
        drawable->m_reinsertQueued = true;
        m_updateQueue.push_back(drawable);
    }
}

void Octree::removeDrawable(OctreeNode* drawable) {
    if (!drawable)
        return;

    removeDrawableFromQueue(drawable, m_updateQueue);
    if (drawable->m_octant) {
        removeDrawable(drawable, drawable->m_octant);
        drawable->m_octant = nullptr;
    }
}

void Octree::removeDrawableFromQueue(OctreeNode* drawable, std::vector<OctreeNode*>& drawables) {
    auto it = std::find(drawables.begin(), drawables.end(), drawable);
    if (it != drawables.end()) {
        *it = drawables.back();
        drawables.pop_back();
    }
}

void Octree::reinsertDrawables(std::vector<OctreeNode*>& drawables) {
    for (OctreeNode* drawable : drawables) {
        if (!drawable) continue;

        const BoundingBox& box = drawable->getWorldBoundingBox();
        Vector3f boxSize = box.getSize();
        Octant* oldOctant = drawable->m_octant;
        Octant* newOctant = &m_root;

        // Passenden tiefsten Octant im Baum suchen
        while (true) {
            bool inserted = false;
            if (newOctant->m_level > 1) {
                unsigned char index = newOctant->getChildIndex(box.getCenter());
                Octant* child = newOctant->getChild(index);
                if (!child) {
                    child = createChildOctant(newOctant, index);
                }
                if (child && child->fitBoundingBox(box, boxSize)) {
                    newOctant = child;
                    inserted = true;
                }
            }
            if (!inserted) {
                break;
            }
        }

        if (newOctant != oldOctant) {
            if (oldOctant) {
                removeDrawable(drawable, oldOctant);
            }
            addDrawable(drawable, newOctant);
        }
        else if (oldOctant) {
            oldOctant->markCullingBoxDirty();
        }
    }
}

void Octree::addDrawable(OctreeNode* drawable, Octant* octant) {
    octant->m_octreeNodes.push_back(drawable);
    drawable->m_octant = octant;
    octant->markCullingBoxDirty();
}

void Octree::removeDrawable(OctreeNode* drawable, Octant* octant) {
    auto& nodes = octant->m_octreeNodes;
    auto it = std::find(nodes.begin(), nodes.end(), drawable);
    if (it != nodes.end()) {
        *it = nodes.back();
        nodes.pop_back();
    }

    octant->markCullingBoxDirty();

    // Leere Blatt-Octanten wieder aufräumen
    while (octant && octant->m_parent && octant->m_octreeNodes.empty() && octant->m_numChildren == 0) {
        Octant* parent = octant->m_parent;
        deleteChildOctant(parent, octant->m_childIndex);
        octant = parent;
    }
}

Octant* Octree::createChildOctant(Octant* octant, unsigned char index) {
    if (octant->m_children[index])
        return octant->m_children[index];

    Vector3f newMin = octant->m_center - octant->m_halfSize;
    Vector3f newMax = octant->m_center;

    if (index & 1) { newMin[0] += octant->m_halfSize[0]; newMax[0] += octant->m_halfSize[0]; }
    if (index & 2) { newMin[1] += octant->m_halfSize[1]; newMax[1] += octant->m_halfSize[1]; }
    if (index & 4) { newMin[2] += octant->m_halfSize[2]; newMax[2] += octant->m_halfSize[2]; }

    Octant* child = new Octant();
    child->Initialize(octant, BoundingBox(newMin, newMax), octant->m_level - 1, index);

    octant->m_children[index] = child;
    ++octant->m_numChildren;

    if (octant == &m_root) {
        m_rootLevelOctants.push_back(child);
    }

    return child;
}

void Octree::deleteChildOctant(Octant* octant, unsigned char index) {
    Octant* child = octant->m_children[index];
    if (!child)
        return;

    deleteChildOctants(child, false);

    if (octant == &m_root) {
        auto it = std::find(m_rootLevelOctants.begin(), m_rootLevelOctants.end(), child);
        if (it != m_rootLevelOctants.end()) {
            *it = m_rootLevelOctants.back();
            m_rootLevelOctants.pop_back();
        }
    }

    delete child;
    octant->m_children[index] = nullptr;
    --octant->m_numChildren;
}

void Octree::deleteChildOctants(Octant* octant, bool deletingOctree) {
    for (size_t i = 0; i < NUM_OCTANTS; ++i) {
        if (octant->m_children[i]) {
            deleteChildOctants(octant->m_children[i], deletingOctree);
            delete octant->m_children[i];
            octant->m_children[i] = nullptr;
        }
    }
    octant->m_numChildren = 0;
    if (octant == &m_root) {
        m_rootLevelOctants.clear();
    }
}

void Octree::collectDrawables(std::vector<OctreeNode*>& result, Octant* octant) const {
    for (OctreeNode* node : octant->m_octreeNodes) {
        result.push_back(node);
    }
    if (octant->m_numChildren > 0) {
        for (size_t i = 0; i < NUM_OCTANTS; ++i) {
            if (octant->m_children[i]) {
                collectDrawables(result, octant->m_children[i]);
            }
        }
    }
}