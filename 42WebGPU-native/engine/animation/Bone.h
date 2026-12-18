#pragma once
#include <list>
#include <memory>
#include <string>

#include <engine/Vector.h>
#include "AnimationState.h"

class Bone : public StateBone {

	friend class AnimatedMesh;
	friend class AnimatedModel;
	friend class AnimationState;

public:

	Bone();
	~Bone();
	
	void countChildBones();

	size_t getNumChildBones() const;

	void setPosition(const Vector3f& position);
	void setOrientation(const Quaternion& orientation);
	void setOrientation(float pitch, float yaw, float roll);
	void setScale(const Vector3f& scale);
	void setName(const std::string& name);
	void setParent(Bone* node);
	void setIsRootBone(bool rootBone);
	void setAnimationEnabled(bool enable);
	void setTransformSilent(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale);
	void setTransform(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale) override;

	const Vector3f& getPosition() const override;
	const Quaternion& getOrientation() const override;
	const Vector3f& getScale() const override;
	const std::string& getName() const override;

	bool isRootBone() const;
	void setHasParent(bool hasParent);
	void rotate(float pitch, float yaw, float roll);

	const Matrix4f& getWorldTransformation() const;
	const Matrix4f& getTransformationSOP() const;

protected:

	void OnTransformChanged();	
	Bone* findChild(const std::string& name, bool recursive) const override;

private:
	
	Bone* addChild(Bone* node);
	void eraseChild(Bone* child);
	void eraseAllChildren(size_t offset = 0u);
	

	Bone* m_parent;
	std::list<std::unique_ptr<Bone>> m_children;
	
	size_t m_numChildBones;
	bool m_isRootBone;
	bool m_hasParent;

	mutable bool m_isDirty;

	std::string m_name;
	Vector3f m_position;
	Vector3f m_scale;
	Quaternion m_orientation;
	Matrix4f m_offsetMatrix;

	mutable Matrix4f m_modelMatrix;
	static thread_local Matrix4f Transformation;
};