#pragma once

#include <string>
#include <engine/Vector.h>
#include <engine/BoundingBox.h>

struct BoneDescription {
	BoneDescription();
	~BoneDescription();
	std::string name;
	Vector3f initialPosition;
	Quaternion initialRotation;
	Vector3f initialScale;
	Matrix4f offsetMatrix;
	int parentIndex;
	float radius;

	bool active;
	BoundingBox boundingBox;
};