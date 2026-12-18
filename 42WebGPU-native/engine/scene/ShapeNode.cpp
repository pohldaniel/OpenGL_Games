#include <WebGPU/WgpDebugRenderer.h>
#include "ShapeNode.h"

ShapeNode::ShapeNode(const Shape& shape) : 
	OctreeNode(), 
	shape(shape), 
	m_localBoundingBox(&shape.getMin()[0], &shape.getMax()[0]){

}

ShapeNode::~ShapeNode() {

}

void ShapeNode::addChild(ShapeNode* node) {
	SceneNode::addChild(node);
}

const Shape& ShapeNode::getShape() const {
	return shape;
}

const BoundingBox& ShapeNode::getLocalBoundingBox() const {
	return m_localBoundingBox;
}