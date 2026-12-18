#pragma once

#include <engine/shape/Shape.h>
#include <engine/BoundingBox.h>
#include "OctreeNode.h"

class ShapeNode : public OctreeNode {

public:

	ShapeNode(const Shape& shape);
	~ShapeNode();

	using SceneNode::addChild;
	void addChild(ShapeNode* node);
	const Shape& getShape() const;

protected:

	const BoundingBox& getLocalBoundingBox() const;

private:

	const Shape& shape;
	BoundingBox m_localBoundingBox;
};