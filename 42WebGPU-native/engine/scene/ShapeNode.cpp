#include <WebGPU/WgpDebugRenderer.h>
#include "ShapeNode.h"

ShapeNode::ShapeNode(const Shape& shape) : OctreeNode(&shape.getMin()[0], &shape.getMax()[0]), shape(shape) {
	
}

ShapeNode::~ShapeNode() {

}

void ShapeNode::addChild(ShapeNode* node) {
	SceneNode::addChild(node);
}

const Shape& ShapeNode::getShape() const {
	return shape;
}