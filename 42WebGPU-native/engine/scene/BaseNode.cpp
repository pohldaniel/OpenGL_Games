#include "BaseNode.h"

BaseNode::BaseNode() : Node(), Object(), m_isDirty(true){

}

BaseNode::BaseNode(const BaseNode& rhs) : Node(rhs)  , Object(rhs){
	m_isDirty = rhs.m_isDirty;
}

BaseNode& BaseNode::operator=(const BaseNode& rhs) {
	Node::operator=(rhs);
	Object::operator=(rhs);
	m_isDirty = rhs.m_isDirty;
	return *this;
}

BaseNode::BaseNode(BaseNode&& rhs) noexcept : Node(rhs), Object(rhs) {
	m_isDirty = rhs.m_isDirty;
}

BaseNode& BaseNode::operator=(BaseNode&& rhs) noexcept {
	Node::operator=(rhs);
	Object::operator=(rhs);
	m_isDirty = rhs.m_isDirty;
	return *this;
}

void BaseNode::OnTransformChanged() {

	if (m_isDirty) {
		return;
	}
	
	for (auto&& child : m_children) {
		static_cast<BaseNode*>(child.get())->OnTransformChanged();
	}

	m_isDirty = true;
}

void BaseNode::setScale(float sx, float sy, float sz) {
	Object::setScale(sx, sy, sz);
	OnTransformChanged();
}

void BaseNode::setScale(const Vector3f& scale) {
	Object::setScale(scale);
	OnTransformChanged();
}

void BaseNode::setScale(float s) {
	Object::setScale(s);
	OnTransformChanged();
}

void BaseNode::setPosition(float x, float y, float z) {
	Object::setPosition(x, y, z);
	OnTransformChanged();
}

void BaseNode::setPosition(const Vector3f& position) {
	Object::setPosition(position);
	OnTransformChanged();	
}

void BaseNode::setOrientation(const Vector3f& axis, float degrees) {
	Object::setOrientation(axis, degrees);
	OnTransformChanged();
}

void BaseNode::setOrientation(float degreesX, float degreesY, float degreesZ) {
	Object::setOrientation(degreesX, degreesY, degreesZ);
	OnTransformChanged();
}

void BaseNode::setOrientation(const Vector3f& euler) {
	Object::setOrientation(euler);
	OnTransformChanged();
}

void BaseNode::setOrientation(const Quaternion& orientation) {
	Object::setOrientation(orientation);
	OnTransformChanged();
}

void BaseNode::setOrientation(float x, float y, float z, float w) {
	Object::setOrientation(x, y, z, w);
	OnTransformChanged();
}

void BaseNode::translate(const Vector3f& trans) {
	Object::translate(trans);
	OnTransformChanged();
}

void BaseNode::translate(float dx, float dy, float dz) {
	Object::translate(dx, dy, dz);
	OnTransformChanged();
}

void BaseNode::translateRelative(const Vector3f& trans) {
	Object::translateRelative(trans);
	OnTransformChanged();
}

void BaseNode::translateRelative(float dx, float dy, float dz) {
	Object::translateRelative(dx, dy, dz);
	OnTransformChanged();
}

void BaseNode::scale(const Vector3f& scale) {
	Object::scale(scale);
	OnTransformChanged();
}

void BaseNode::scale(float sx, float sy, float sz) {
	Object::scale(sx, sy, sz);
	OnTransformChanged();
}

void BaseNode::scale(float s) {
	Object::scale(s);
	OnTransformChanged();
}

void BaseNode::rotate(float pitch, float yaw, float roll) {
	Object::rotate(pitch, yaw, roll);
	OnTransformChanged();
}

void BaseNode::rotate(const Vector3f& eulerAngle) {
	Object::rotate(eulerAngle);
	OnTransformChanged();
}

void BaseNode::rotate(const Vector3f& axis, float degrees) {
	Object::rotate(axis, degrees);
	OnTransformChanged();
}

void BaseNode::rotate(const Quaternion& orientation) {
	Object::rotate(orientation);
	OnTransformChanged();
}

void BaseNode::rotate(float x, float y, float z, float w) {
	Object::rotate(x, y, z, w);
	OnTransformChanged();
}