#include "BoneDescription.h"

BoneDescription::BoneDescription() :
	initialPosition(Vector3f::ZERO),
	initialRotation(Quaternion::IDENTITY),
	initialScale(Vector3f::ONE),
	offsetMatrix(Matrix4f::IDENTITY),
	parentIndex(0),
	radius(0.0f),
	active(true) {
}

BoneDescription::~BoneDescription() {

}