#include "BoneNode.h"

BoneNode::BoneNode() : StateBone(), m_numChildBones(0), m_isRootBone(false) {

}

BoneNode::~BoneNode() {

}

const Vector3f& BoneNode::getPosition() const {
	return SceneNode::getPosition();
}

const Quaternion& BoneNode::getOrientation() const {
	return SceneNode::getOrientation();
}

const Vector3f& BoneNode::getScale() const {
	return SceneNode::getScale();
}

const std::string& BoneNode::getName() const {
	return m_name;
}

StateBone* BoneNode::findChild(const std::string& name, bool recursive) const {
	return SceneNode::findChild<BoneNode>(name, true);
}

void BoneNode::countChildBones() {
	m_numChildBones = 0;

	for (auto it = m_children.begin(); it != m_children.end(); ++it) {
		if (dynamic_cast<BoneNode*>((*it).get()))
			++m_numChildBones;
	}
}

void BoneNode::OnTransformChanged() {
	SceneNode::OnTransformChanged();
}

void BoneNode::setIsRootBone(bool rootBone) {
	m_isRootBone = rootBone;
}

const bool BoneNode::isRootBone() const {
	return m_isRootBone;
}

unsigned int BoneNode::getNumChildBones() const {
	return m_numChildBones;
}

void BoneNode::setTransformSilent(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale) {
	m_position = position;
	m_orientation = rotation;
	m_scale = scale;
}

void BoneNode::setTransform(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale) {
	setTransformSilent(position, rotation, scale);
	OnTransformChanged();
}