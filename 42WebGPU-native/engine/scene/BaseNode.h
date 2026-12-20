#pragma once

#include <list>
#include <functional>
#include <memory>
#include "../Object.h"
#include "Node.h"

class BaseNode : public Node, public Object {

	friend class SceneNode;

public:

	BaseNode();
	BaseNode(const BaseNode& rhs);
	BaseNode& operator=(const BaseNode& rhs);
	BaseNode(BaseNode&& rhs) noexcept;
	BaseNode& operator=(BaseNode&& rhs) noexcept;

	virtual const Matrix4f& getWorldTransformation() const = 0;
	virtual const Vector3f& getWorldPosition(bool update = true) const = 0;
	virtual const Vector3f& getWorldScale(bool update = true) const = 0;
	virtual const Quaternion& getWorldOrientation(bool update = true) const = 0;

	void setScale( float sx, float sy, float sz) override;
	void setScale(const Vector3f& scale) override;
	void setScale(float s) override;

	void setPosition(float x, float y, float z) override;
	void setPosition(const Vector3f& position) override;

	void setOrientation(const Vector3f& axis, float degrees) override;
	void setOrientation(float degreesX, float degreesY, float degreesZ) override;
	void setOrientation(const Vector3f& euler) override;
	void setOrientation(const Quaternion& orientation) override;
	void setOrientation(float x, float y, float z, float w) override;

	void translate(const Vector3f& trans) override;
	void translate(float dx, float dy, float dz) override;

	void translateRelative(const Vector3f& trans) override;
	void translateRelative(float dx, float dy, float dz) override;

	void scale(const Vector3f& scale) override;
	void scale(float sx, float sy, float sz) override;
	void scale(float s) override;

	void rotate(float pitch, float yaw, float roll) override;
	void rotate(const Vector3f& eulerAngle) override;
	void rotate(const Vector3f& axis, float degrees) override;
	void rotate(const Quaternion& orientation) override;
	void rotate(float x, float y, float z, float w) override;

protected:

	virtual void OnTransformChanged();	mutable bool m_isDirty;
};