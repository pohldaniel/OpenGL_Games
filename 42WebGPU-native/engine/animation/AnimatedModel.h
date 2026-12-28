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
#include "Animatable.h"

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

	const Quaternion& getOrientation() const;

	unsigned int getStride() const override;
	const Mesh* getMesh(unsigned short index = 0u) const;
	const std::vector<Mesh*>& getMeshes() const;
	const Matrix4f& getWorldTransformation() const;
	Mesh* mesh(unsigned short index = 0u) const;
	const BoundingBox& getBoundingBox() const;

private:

	aiNode* searchNode(aiNode* node, std::vector<std::string>& boneList);
	void fetchAiHierarchy(aiNode* node, std::vector<BoneDescription>& boneDescriptions, int parentIndex = 0);
	void printAiHierarchy(aiNode* node);

	unsigned int m_numberOfTriangles, m_numberOfMeshes, m_stride;

	bool m_hasTextureCoords, m_hasNormals, m_hasTangents, m_hasMaterial;
	bool m_isStacked;

	BoundingBox m_boundingBox;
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
	
private:

	AnimatedModel* m_model;
	
	unsigned short m_numBones;
	Matrix4f* m_skinMatrices;
	mutable Bone** m_bones;
	Bone* m_rootBone;

	std::vector<std::string> m_boneList;
	mutable std::vector<std::array<float, 4>> m_weights;
	mutable std::vector<std::array<unsigned int, 4>> m_joints;
	mutable std::vector<BoneDescription> m_boneDescriptions;

	mutable short m_materialIndex;
	mutable short m_textureIndex;
};