#include <array>
#include <WebGPU/WgpDebugRenderer.h>

#include "../octree/Octree.h"
#include "OctreeNode.h"

OctreeNode::OctreeNode() : 
	SceneNode(),  
	m_reinsertQueued(false) {
	
}

OctreeNode::~OctreeNode() {
	removeFromOctree();
}

void OctreeNode::OnRenderAABB(const Vector4f& color) const {
	const BoundingBox& boundingBox = getWorldBoundingBox();
	WgpDebugRenderer::Get().OnBoundingBox(boundingBox.min, boundingBox.max, color);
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
		m_worldBoundingBox = getLocalBoundingBox().transformed(getWorldTransformation());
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

void OctreeNode::setOccluder(bool occluder) {
	m_occluder = occluder;
}

bool OctreeNode::isOccluder() const {
	return m_occluder;
}

void OctreeNode::setLastFrameNumber(unsigned short lastFrameNumber) { 
	m_lastFrameNumber = lastFrameNumber; 
}

/*bool OctreeNode::wasInView() const {
	return m_frameNumber ? wasInView(*m_frameNumber) : true;
}

bool OctreeNode::wasInView(unsigned short frameNumber) const {
	if (frameNumber == 1 && m_lastFrameNumber == 0) return true;

	unsigned short previousFrameNumber = frameNumber - 1;
	if (!previousFrameNumber)
		--previousFrameNumber;
	return m_lastFrameNumber == previousFrameNumber;
}*/

bool OctreeNode::wasInView() const {
	return m_frameNumber ? wasInView(*m_frameNumber) : true;
}

bool OctreeNode::wasInView(unsigned short frameNumber) const {
	if (frameNumber == 0 && m_lastFrameNumber == 0)
		return true;

	return m_lastFrameNumber == frameNumber;
}