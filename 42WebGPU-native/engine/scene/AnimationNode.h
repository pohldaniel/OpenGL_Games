#pragma once
#include <memory>
#include "../animation/AnimatedModel.h"
#include "../animation/Bone.h"
#include "OctreeNode.h"
#include "BoneNode.h"

class AnimationState;
class AnimationNode : public OctreeNode {

	friend class AnimationController;

public:

	AnimationNode(const AnimatedModel& animatedModel);
	~AnimationNode();

	void OnOctreeSet(Octree* octree) override;
	void update(const float dt);

protected:

	const BoundingBox& getLocalBoundingBox() const;

private:

	void OnTransformChanged() override;
	void OnBoundingBoxChanged() override;
	void OnAnimationOrderChanged();
	void OnAnimationChanged();
	void updateWorldBoundingBox() const;

	void updateAnimation(float dt);
	void updateSkinning();
	void createBones();
	void cleanup();

	mutable BoundingBox m_boneBoundingBox;
	mutable bool m_boneBoundingBoxDirty;

	mutable bool m_animationDirty;
	mutable bool m_skinningDirty;
	bool m_animationOrderDirty;
	bool m_hasAnimationController;
	unsigned short m_numBones;

	BoneNode* m_rootBone;
	BoneNode** m_bones;
	Matrix4f* m_skinMatrices;
	std::vector<std::shared_ptr<AnimationState>> m_animationStates;

	const AnimatedModel& animatedModel;
	const std::vector<BoneDescription>& boneDescriptions;

	static bool CompareAnimationStates(const std::shared_ptr<AnimationState>& lhs, const std::shared_ptr<AnimationState>& rhs);
};