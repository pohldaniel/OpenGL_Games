#pragma once

#include <vector>
#include <array>
#include <atomic>
#include <utility>

#include <WebGPU/WgpTexture.h>
#include <WebGPU/WgpOcclusionCulling.h>

#include "../scene/OctreeNode.h"
#include "../Frustum.h"
#include "../BoundingBox.h"
#include "../WorkQueue.h"
#include "Batch.h"

static const size_t NUM_OCTANTS = 8;
static const size_t NUM_OCTANT_TASKS = 9;
static const unsigned LAYERMASK_ALL = 0xffffffff;
static const float OCCLUSION_QUERY_INTERVAL = 0.133333f;

enum OctreeDebugFlags : unsigned int {
    OCTREE_DEBUG_NONE = 0,
    OCTREE_DEBUG_NODES = 1 << 0,
    OCTREE_DEBUG_OCTANTS = 1 << 1,
    OCTREE_DEBUG_LEAF_ONLY = 1 << 2,
    OCTREE_DEBUG_VISIBILITY = 1 << 3
};

enum OctantVisibility {
    VIS_OUTSIDE_FRUSTUM = 0,
    VIS_OCCLUDED,
    VIS_OCCLUDED_UNKNOWN,
    VIS_VISIBLE_UNKNOWN,
    VIS_VISIBLE
};

struct ReinsertDrawablesTask;
class Camera;
class Octant {
    friend class Octree;

public:
    Octant();
    ~Octant();

    void Initialize(Octant* parent, const BoundingBox& boundingBox, unsigned char level, unsigned char childIndex);
    void OnRenderAABB(const Vector4f& color = { 1.0f, 0.0f, 0.0f, 1.0f }) const;

    const BoundingBox& getCullingBox() const;
    const std::vector<OctreeNode*>& getOctreeNodes() const;
    bool hasChildren() const;
    Octant* getChild(size_t index) const;
    Octant* getParent() const;
    unsigned char getChildIndex(const Vector3f& position) const;

    void OnOcclusionQueryResult(bool visible);
    OctantVisibility getVisibility() const;
    void setOcclusionQueryPending(bool pending);
    bool hasOccluders() const;
    unsigned char getLevel() const;

private:

    bool fitBoundingBox(const BoundingBox& box, const Vector3f& boxSize) const;
    void markCullingBoxDirty(bool force = false) const;
    void updateCullingBox() const;

    mutable BoundingBox m_cullingBox;
    std::vector<OctreeNode*> m_octreeNodes;
    BoundingBox m_fittingBox;
    Vector3f m_center;
    Vector3f m_halfSize;
    Octant* m_children[NUM_OCTANTS];
    Octant* m_parent;
    unsigned char m_numChildren;
    unsigned char m_level;
    unsigned char m_childIndex;
    mutable bool m_cullingBoxDirty;
    bool m_drawDebug;

    void pushVisibilityToChildren(Octant* octant, OctantVisibility newVisibility);
    void setVisibility(OctantVisibility newVisibility, bool pushToChildren = false);
    bool checkNewOcclusionQuery(float dt);

    OctantVisibility m_visibility;
    float m_occlusionQueryTimer;
    bool m_occlusionQueryPending;
    unsigned int m_numOccluders;
};

class Octree {
    friend class OctreeNode;

    struct CollectOctantsTask : public MemberFunctionTask<Octree> {
        CollectOctantsTask(Octree* object, MemberWorkFunctionPtr function)
            : MemberFunctionTask<Octree>(object, function) {}
        Octant* startOctant = nullptr;
        size_t resultIdx = 0;
    };

    struct CollectBatchesTask : public MemberFunctionTask<Octree> {
        CollectBatchesTask(Octree* object, MemberWorkFunctionPtr function) : MemberFunctionTask<Octree>(object, function) {}
        std::vector<std::pair<Octant*, unsigned char > > octants;
        std::vector<Batch> batches;
    };

    struct ReinsertDrawablesTask : public MemberFunctionTask<Octree> {
        ReinsertDrawablesTask(Octree* object, MemberWorkFunctionPtr function)
            : MemberFunctionTask<Octree>(object, function) {}

        OctreeNode** start = nullptr;
        OctreeNode** end = nullptr;
    };

public:
    struct ThreadOctantResult {
        void Clear();
        size_t drawableAcc = 0;
        size_t taskOctantIdx = 0;
        size_t batchTaskIdx = 0;
        std::vector<std::pair<Octant*, unsigned char>> octants;
        std::vector<Octant*> occlusionQueries;
        std::vector<CollectBatchesTask*> collectBatchesTasks;
    };

    Octree(const Camera& camera, const Frustum& frustum, const float& dt);
    ~Octree();

    void OnRenderAABB(const Vector4f& color = { 1.0f, 0.0f, 0.0f, 1.0f });
    void OnDebug(unsigned int flags = OCTREE_DEBUG_NODES | OCTREE_DEBUG_OCTANTS) const;

    void update();
    void finishUpdate();
    void resize(const BoundingBox& boundingBox, int numLevels);
    void setThreadedUpdate(bool threadedUpdate);
    void queueUpdate(OctreeNode* drawable);
    void removeDrawable(OctreeNode* drawable);

    template <class T>
    void findDrawables(std::vector<OctreeNode*>& result, const T& volume, unsigned short drawableFlags, unsigned layerMask = LAYERMASK_ALL) const;

    bool getThreadedUpdate() const;
    Octant* getRoot() const;

    void collectOctants(Octant* octant, ThreadOctantResult& result, unsigned char planeMask = 0x3f);
    void collectOctantsWork(Task* task, unsigned threadIndex);
    void updateOctree();
    void updateFrameNumber();

    void setUseCulling(bool useCulling);
    const std::vector<Octant*>& getRootLevelOctants() const;
    const ThreadOctantResult* getOctantResults() const;
    const BatchQueue& getOpaqueBatches() const;

    void setUseOcclusionCulling(bool useOcclusionCulling);
    void addOcclusionQuery(Octant* octant, ThreadOctantResult& result, unsigned char planeMask);
    const std::vector<Octant*>& getPendingOcclusionQueries() const;

    void initOcclusion(WGPUDevice device, uint32_t width, uint32_t height, WGPUTextureFormat depthFormat);
    void resizeOcclusion(uint32_t width, uint32_t height);
    void encodeOcclusionQueries(WGPUCommandEncoder commandEncoder, WGPUQueue queue, const float* viewProjection);
    void OnPostDraw();

    WgpTexture& getOccluderDepth();

private:

    void reinsertDrawables(std::vector<OctreeNode*>& drawables);
    void removeDrawableFromQueue(OctreeNode* drawable, std::vector<OctreeNode*>& drawables);
    void addDrawable(OctreeNode* drawable, Octant* octant);
    void removeDrawable(OctreeNode* drawable, Octant* octant);
    Octant* createChildOctant(Octant* octant, unsigned char index);
    void deleteChildOctant(Octant* octant, unsigned char index);
    void deleteChildOctants(Octant* octant, bool deletingOctree);
    void collectDrawables(std::vector<OctreeNode*>& result, Octant* octant) const;
    void checkReinsertWork(Task* task, unsigned threadIndex);
  
    template <class T>
    void collectDrawables(std::vector<OctreeNode*>& result, Octant* octant, const T& volume, unsigned short drawableFlags, unsigned layerMask) const;
    void collectBatchesWork(Task* task_, unsigned threadIndex);
    void updateEffectiveOcclusionState();

    volatile bool m_threadedUpdate;
    std::vector<OctreeNode*> m_updateQueue;
    BoundingBox m_worldBoundingBox;
    Octant m_root;
    std::vector<Octant*> m_rootLevelOctants;
    ThreadOctantResult* m_octantResults;
    std::vector<ReinsertDrawablesTask*> m_reinsertTasks;
    std::vector<OctreeNode*>* m_reinsertQueues;
    std::atomic<int> m_numPendingReinsertionTasks;

    CollectOctantsTask* m_collectOctantsTasks[NUM_OCTANT_TASKS];
    BatchQueue m_opaqueBatches;

    unsigned short m_frameNumber;
    bool m_useCulling;
    bool m_occlusionCulling;
    bool m_wasOlusionCulling;

    const Frustum& frustum;
    const Camera& camera;
    const float& m_dt;
    WorkQueue* workQueue;

    std::vector<Octant*> m_occlusionQueries;
    std::atomic<int> m_numPendingBatchTasks;

    WgpOcclusionCulling m_wgpOcclusionCulling;
    WgpTexture m_wgpOccluderDepth;
};