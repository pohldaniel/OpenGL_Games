#pragma once

#include "../animation/AnimationState.h"
#include "SceneNode.h"

class BoneNode : public SceneNode , public StateBone {

	friend class AnimationState;
	friend class AnimationNode;
	friend class AnimatedMesh;

public:

	BoneNode();
	~BoneNode();

	const Vector3f& getPosition() const override;
	const Quaternion& getOrientation() const override;
	const Vector3f& getScale() const override;
	const std::string& getName() const override;

	void countChildBones();
	void setIsRootBone(bool rootBone);
	const bool isRootBone() const;

	void setTransformSilent(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale);
	void setTransform(const Vector3f& position, const Quaternion& rotation, const Vector3f& scale) override;

	unsigned int getNumChildBones() const;

protected:

	void OnTransformChanged() override;
	StateBone* findChild(const std::string& name, bool recursive) const override;

private:

	unsigned int m_numChildBones;
	bool m_isRootBone;
	Matrix4f m_offsetMatrix;
};