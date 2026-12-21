#pragma once

#include <vector>
#include <array>
#include <map>
#include <filesystem>
#include <fstream>

#include <engine/animation/BoneDescription.h>
#include <engine/animation/Animation.h>
#include <engine/BoundingBox.h>

namespace Utils {
	union UFloat {
		float flt;
		unsigned char c[4];
	};

	union UShort {
		short shrt;
		unsigned char c[2];
	};

	union UBool {
		bool bl;
		unsigned char c[1];
	};

	union UInt {
		int nt;
		unsigned char c[4];
	};

	union UUint {
		unsigned int unt;
		unsigned char c[4];
	};

	enum VertexElementSemantic {
		SEM_POSITION = 0,
		SEM_NORMAL,
		SEM_BINORMAL,
		SEM_TANGENT,
		SEM_TEXCOORD,
		SEM_COLOR,
		SEM_BLENDWEIGHTS,
		SEM_BLENDINDICES,
		SEM_OBJECTINDEX,
		MAX_VERTEX_ELEMENT_SEMANTICS
	};

	const unsigned ELEMENT_TYPESIZES[] = {
		sizeof(int),
		sizeof(float),
		2 * sizeof(float),
		3 * sizeof(float),
		4 * sizeof(float),
		sizeof(unsigned),
		sizeof(unsigned)
	};

	struct GeometryDesc {
		float lodDistance;
		unsigned vbRef;
		unsigned ibRef;
		unsigned drawStart;
		unsigned drawCount;
	};

	float bytesToFloatLE(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3);
	float bytesToFloatBE(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3);
	int bytesToIntLE(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3);
	int bytesToIntBE(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3);
	unsigned int bytesToUIntLE(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3);
	unsigned int bytesToUIntBE(unsigned char b0, unsigned char b1, unsigned char b2, unsigned char b3);
	short bytesToShortLE(unsigned char b0, unsigned char b1);
	short bytesToShortBE(unsigned char b0, unsigned char b1);
	bool bytesToBool(unsigned char b0);

	struct MdlcIO {
		void meshToMdlc(const char* out, const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, uint32_t stride);
		void meshToMdlc(const char* out, const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, uint32_t stride, const std::vector<std::array<float, 4>>& weights, const std::vector<std::array<unsigned int, 4>>& joints);
		void meshToMdlc(const char* out, const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, uint32_t stride, const std::vector<std::array<float, 4>>& weights, const std::vector<std::array<unsigned int, 4>>& joints, const std::vector<BoneDescription>& boneDescriptions);

		void mdlcMeshToBuffer(const char* in, std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, uint32_t& stride);
		void mdlcMeshToBuffer(const char* in, std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, uint32_t& stride, std::vector<std::array<float, 4>>& weights, std::vector<std::array<unsigned int, 4>>& joints);
		void mdlcMeshToBuffer(const char* in, std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, uint32_t& stride, std::vector<std::array<float, 4>>& weights, std::vector<std::array<unsigned int, 4>>& joints, std::vector<BoneDescription>& boneDescriptions);


		void animationToAnic(const char* out, const std::string& animationName, float length, const std::vector<AnimationTrack>& animationTracks);
		void anicToBuffer(const char* in, std::string& animationName, float& length, std::map<std::string, AnimationTrack>& animationTracks, bool xyzw = true);
	};

	struct JsonIO {
		void jsonToObj(const char* path, const char* outFileObj);
	};

	struct Umd2IO {
		void umd2ToBuffer(const char* path, std::array<float, 3> scale, std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, uint32_t& stride, std::vector<std::array<float, 4>>& weights, std::vector<std::array<unsigned int, 4>>& joints, std::vector<BoneDescription>& boneDescriptions, BoundingBox& boundingBox);
		
	};

	struct MdlIO {
		void mdlToBuffer(const char* filename, float scale, std::vector<float>& vertexBufferOut, std::vector<unsigned int>& indexBufferOut);
		void mdlToBuffer(const char* filename, std::array<float, 3> scale, std::vector<float>& vertexBufferOut, std::vector<unsigned int>& indexBufferOut);

		void mdlToBuffer(const char* path, float scale, std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, std::vector<std::array<float, 4>>& weights, std::vector<std::array<unsigned int, 4>>& joints, std::vector<std::vector<GeometryDesc>>& geomDescs, std::vector<BoneDescription>& boneDescriptions, BoundingBox& boundingBox);
		void mdlToBuffer(const char* path, std::array<float, 3> scale, std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, std::vector<std::array<float, 4>>& weights, std::vector<std::array<unsigned int, 4>>& joints, std::vector<std::vector<GeometryDesc>>& geomDescs, std::vector<BoneDescription>& boneDescriptions, BoundingBox& boundingBox);
	};
};