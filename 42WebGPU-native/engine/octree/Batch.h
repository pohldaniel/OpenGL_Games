#pragma once
#include <vector>

class OctreeNode;

enum BatchSortMode {
    SORT_STATE = 0,
    SORT_FRONT_TO_BACK
};

struct Batch {
    int sortKey = 0;
    float distance = 0.0f;
    OctreeNode* octreeNode = nullptr;
};

struct BatchQueue {
    void clear();
    void sort(BatchSortMode sortMode);
    bool hasBatches() const;
    size_t getSize() const;

    std::vector<Batch> m_batches;
};