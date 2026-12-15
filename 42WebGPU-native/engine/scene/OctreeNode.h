#pragma once

#include <engine/BoundingBox.h>
#include "SceneNode.h"

class Octant;
class Octree;
class OctreeNode : public SceneNode {

	friend class Octant;
	friend class Octree;

public:

	OctreeNode(const Vector3f min, const Vector3f max);
	~OctreeNode();

	void OnRenderAABB() const override;
	void OnOctreeSet(Octree* octree); 
	void removeFromOctree(); 
	void OnTransformChanged() override;
	const BoundingBox& getWorldBoundingBox() const;

	Octant* getOctant() const;
	Octree* getOctree() const;
	void setSortKey(int sortKey);
	const int getSortKey() const;
	void setOccluder(bool occluder);
	bool isOccluder() const;

	void setLastFrameNumber(unsigned short lastFrameNumber);
	bool wasInView() const;
	bool wasInView(unsigned short frameNumber) const;

	using SceneNode::addChild;

protected:

	virtual void OnBoundingBoxChanged();

private:

	mutable BoundingBox m_localBoundingBox;
	mutable BoundingBox m_worldBoundingBox;

    Octant* m_octant = nullptr; 
	Octree* m_octree = nullptr;
	mutable bool m_reinsertQueued = false; 
	mutable bool m_worldBoundingBoxDirty = true;
	unsigned short* m_frameNumber = nullptr;
	unsigned short m_lastFrameNumber = 0;
	int m_sortKey = 0;
	bool m_occluder = false;
};