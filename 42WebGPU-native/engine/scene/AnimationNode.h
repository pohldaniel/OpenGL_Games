#pragma once
#include <memory>
#include "../animation/AnimatedModel.h"
#include "../animation/Animatable.h"
#include "../animation/Bone.h"
#include "OctreeNode.h"
#include "BoneNode.h"

class AnimationState;
class AnimationNode : public OctreeNode, public Animatable {

	friend class AnimationController;

public:

	AnimationNode(const AnimatedModel& animatedModel);
	~AnimationNode();

	void OnOctreeSet(Octree* octree) override;
	void update(const float dt);

	const Matrix4f* getSkinMatrices() const;
	unsigned short getNumBones() const;
	void setUpdateSilent(bool updateSilent);
	BoneNode* getRootBone();

protected:

	const BoundingBox& getWorldBoundingBox() const override;
	const BoundingBox& getLocalBoundingBox() const override;
	virtual void OnAnimationUpdate(const float dt);
	bool m_updateSilent;

private:

	void OnTransformChanged() override;
	void OnBoundingBoxChanged() override;
	void updateWorldBoundingBox() const;

	void updateSkinning();
	void createBones();
	void cleanup();

	mutable BoundingBox m_boneBoundingBox;
	mutable bool m_boneBoundingBoxDirty;

	mutable bool m_animationDirty;
	mutable bool m_skinningDirty;
	unsigned short m_numBones;
	
	BoneNode* m_rootBone;
	BoneNode** m_bones;
	Matrix4f* m_skinMatrices;

	const AnimatedModel& animatedModel;
	const std::vector<BoneDescription>& boneDescriptions;
};