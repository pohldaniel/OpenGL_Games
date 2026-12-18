#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>

#include <engine/Model.h>
#include <engine/Mesh.h>

#include "../Material.h"
#include "BoneDescription.h"
#include "AnimationState.h"
#include "Bone.h"

struct Animatable {

	friend class AnimationController;

	Animatable();
	virtual ~Animatable() = default;

	virtual AnimationState* addAnimationState(const Animation& animation) = 0;
	virtual AnimationState* addAnimationStateFront(const Animation& animation) = 0;
	virtual AnimationState* findAnimationState(const std::string& name) const = 0;
	virtual void removeAnimationState(const AnimationState* state) = 0;

protected:
	bool m_hasAnimationController;
};

struct WeightData {
	unsigned int vertexId;
	float weight;
	unsigned int boneId;

	WeightData(unsigned int vertexId, float weight, unsigned int boneId) : vertexId(vertexId), weight(weight), boneId(boneId) {}

	bool operator<(const struct WeightData& other) const {
		return vertexId == other.vertexId ? weight < other.weight : vertexId > other.vertexId;
	}
};

struct aiNode;
class AnimatedMesh;
class AnimatedModel : public Model, public Animatable {

	friend class AnimatedMesh;
public:

	AnimatedModel();
	virtual ~AnimatedModel();

	void update(float dt);
	void updateSkinning();
	void applyBindPose(bool onTransformChanged = false);
	void cleanup();

	void loadModel(const std::vector<std::string>& fileNames, short addVirtualRoots = 0);
	void loadModelUmd2(const std::string& path, short addVirtualRoots = 0);
	void loadModelAssimp(const std::string& path, short addVirtualRoots = 0, bool reverseBoneList = false);
	
	void rotate(float pitch, float yaw, float roll);
	void scale(float sx, float sy, float sz);
	void translate(float dx, float dy, float dz);
	void translateRelative(float dx, float dy, float dz);

	void setScale(float sx, float sy, float sz);
	void setOrientation(float pitch, float yaw, float roll);
	void setOrientation(Quaternion orientation);
	void setHasAnimationController(bool hasAnimationController);

	const Quaternion& getOrientation() const;

	AnimationState* findAnimationState(const Animation& animation) const;
	AnimationState* findAnimationState(const std::string& name) const override;
	AnimationState* addAnimationState(const Animation& animation) override;
	AnimationState* addAnimationStateFront(const Animation& animation) override;

	AnimationState* getAnimationState(size_t index) const;
	void removeAnimationState(const Animation& animation);
	void removeAnimationState(const std::string& name);
	void removeAnimationState(const AnimationState* state) override;
	void removeAllAnimationStates();

	unsigned int getStride() const override;
	const Mesh* getMesh(unsigned short index = 0u) const;
	const std::vector<Mesh*>& getMeshes() const;
	const Matrix4f& getWorldTransformation() const;
	Mesh* mesh(unsigned short index = 0u) const;
	std::vector<std::shared_ptr<AnimationState>>& animationStates();
	const BoundingBox& getBoundingBox() const;

private:

	void OnAnimationOrderChanged();
	aiNode* searchNode(aiNode* node, std::vector<std::string>& boneList);
	void fetchAiHierarchy(aiNode* node, std::vector<BoneDescription>& boneDescriptions, int parentIndex = 0);
	void printAiHierarchy(aiNode* node);

	unsigned int m_numberOfTriangles, m_numberOfMeshes, m_stride;

	bool m_hasTextureCoords, m_hasNormals, m_hasTangents, m_hasMaterial;
	bool m_isStacked;

	bool m_animationOrderDirty;
	std::vector<std::shared_ptr<AnimationState>> m_animationStates;
	BoundingBox m_boundingBox;

	static bool CompareAnimationStates(const std::shared_ptr<AnimationState>& lhs, const std::shared_ptr<AnimationState>& rhs);
};

class AnimatedMesh : public Mesh {

	friend AnimatedModel;

public:

	AnimatedMesh(AnimatedModel* model);
	virtual ~AnimatedMesh();
	
	void updateSkinning();
	void applyBindPose(bool transformChanged = false);
	void createBones();
	void cleanup();

	void rotate(float pitch, float yaw, float roll);
	void scale(float sx, float sy, float sz);
	void translate(float dx, float dy, float dz);
	void translateRelative(float dx, float dy, float dz);

	void setScale(float sx, float sy, float sz);
	void setOrientation(float pitch, float yaw, float roll);
	void setOrientation(Quaternion orientation);

	const std::vector<BoneDescription>& getBoneDescriptions() const;
	const std::vector<std::array<float, 4>>& getWeights() const;
	const std::vector<std::array<unsigned int, 4>>& getJoints() const;
	const Matrix4f* getSkinMatrices() const;
	const Matrix4f& getSkinMatrix(size_t index = 0u) const;
	unsigned short getNumBones() const;
	const Bone& getBone(size_t index = 0u) const;
	const Bone* getRootBone() const;
	const Material& getMaterial() const;
	bool hasMaterial() const;

	std::vector<BoneDescription>& boneDescriptions() const;
	std::vector<float>& vertexBuffer() const;
	std::vector<unsigned int>& indexBuffer() const;
	std::vector<std::array<float, 4>>& weights() const;
	std::vector<std::array<unsigned int, 4>>& joints() const;
	Matrix4f* skinMatrices() const;
	unsigned int& stride() const;
	Bone& bone(size_t index = 0u) const;
	Bone**& bones() const;
	mutable std::vector<BoneDescription> m_boneDescriptions;

private:

	AnimatedModel* m_model;
	
	unsigned short m_numBones;
	Matrix4f* m_skinMatrices;
	mutable Bone** m_bones;
	Bone* m_rootBone;

	std::vector<std::string> m_boneList;
	mutable std::vector<std::array<float, 4>> m_weights;
	mutable std::vector<std::array<unsigned int, 4>> m_joints;
	

	mutable short m_materialIndex;
	mutable short m_textureIndex;
};