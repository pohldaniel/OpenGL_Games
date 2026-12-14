#include <array>
#include <WebGPU/WgpDebugRenderer.h>

#include "../octree/Octree.h"
#include "OctreeNode.h"

OctreeNode::OctreeNode(const Vector3f min, const Vector3f max) : SceneNode(), m_localBoundingBox(min, max) {
	
}

OctreeNode::~OctreeNode() {

}

void OctreeNode::OnRenderAABB() const {
	const BoundingBox& boundingBox = getWorldBoundingBox();
	WgpDebugRenderer::Get().OnBoundingBox(boundingBox.min, boundingBox.max, { 0.0f, 1.0f, 0.0f, 1.0f });
}

void OctreeNode::removeFromOctree() {
	if (m_octree) {
		m_octree->removeDrawable(this);
		m_octree = nullptr;
	}
}

void OctreeNode::OnOctreeSet(Octree* octree) {
	removeFromOctree();
	m_octree = octree;
	if (m_octree) {
		m_frameNumber = &m_octree->m_frameNumber;
		updateWorldTransformation();
		m_octree->queueUpdate(this);
	}
}


const BoundingBox& OctreeNode::getWorldBoundingBox() const {
	if (m_worldBoundingBoxDirty) {
		m_worldBoundingBox = m_localBoundingBox.transformed(getWorldTransformation());
		m_worldBoundingBoxDirty = false;
	}
	return m_worldBoundingBox;
}

void OctreeNode::OnTransformChanged() {
	SceneNode::OnTransformChanged();
	OnBoundingBoxChanged();
}

void OctreeNode::OnBoundingBoxChanged() {
	m_worldBoundingBoxDirty = true;

	if (m_octant && !m_reinsertQueued) {
		m_octree->queueUpdate(this);
	}
}

Octant* OctreeNode::getOctant() const {
	return m_octant;
}

Octree* OctreeNode::getOctree() const {
	return m_octree;
}

void OctreeNode::setSortKey(int sortKey) {
	m_sortKey = sortKey;
}

const int OctreeNode::getSortKey() const {
	return m_sortKey;
}