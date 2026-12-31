#pragma once

#include <vector>
#include <array>
#include <cmath>
#include <cfloat>
#include <algorithm>

struct NavVec3 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	NavVec3() = default;
	NavVec3(float _x, float _y, float _z) : x(_x), y(_y), z(_z) {}
	explicit NavVec3(const float* v) : x(v[0]), y(v[1]), z(v[2]) {}

	float& operator[](size_t i) { return (&x)[i]; }
	const float& operator[](size_t i) const { return (&x)[i]; }

	NavVec3 operator+(const NavVec3& rhs) const { return { x + rhs.x, y + rhs.y, z + rhs.z }; }
	NavVec3 operator-(const NavVec3& rhs) const { return { x - rhs.x, y - rhs.y, z - rhs.z }; }
	NavVec3 operator*(float s) const { return { x * s, y * s, z * s }; }

	NavVec3& operator+=(const NavVec3& rhs) { x += rhs.x; y += rhs.y; z += rhs.z; return *this; }
	NavVec3& operator-=(const NavVec3& rhs) { x -= rhs.x; y -= rhs.y; z -= rhs.z; return *this; }

	bool operator==(const NavVec3& rhs) const { return x == rhs.x && y == rhs.y && z == rhs.z; }
	bool operator!=(const NavVec3& rhs) const { return !(*this == rhs); }

	float length() const { return std::sqrt(x * x + y * y + z * z); }
	float lengthSquared() const { return x * x + y * y + z * z; }
	std::array<float, 3> toArray() const { return { x, y, z }; }
	float lengthSqXZ() const { return x * x + z * z; }

	static NavVec3 Min(const NavVec3& a, const NavVec3& b) {
		return { std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z) };
	}

	static NavVec3 Max(const NavVec3& a, const NavVec3& b) {
		return { std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z) };
	}	
};

struct NavMat4 {
	float m[4][4] = {
		{ 1.0f, 0.0f, 0.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f, 0.0f },
		{ 0.0f, 0.0f, 0.0f, 1.0f }
	};

	NavVec3 operator^(const NavVec3& v) const {
		return {
			m[0][0] * v.x + m[1][0] * v.y + m[2][0] * v.z + m[3][0],
			m[0][1] * v.x + m[1][1] * v.y + m[2][1] * v.z + m[3][1],
			m[0][2] * v.x + m[1][2] * v.y + m[2][2] * v.z + m[3][2]
		};
	}
};

struct NavBounds {
	NavVec3 min{ FLT_MAX, FLT_MAX, FLT_MAX };
	NavVec3 max{ -FLT_MAX, -FLT_MAX, -FLT_MAX };

	NavBounds() = default;
	NavBounds(const NavVec3& _min, const NavVec3& _max) : min(_min), max(_max) {}

	void clear() {
		min = { FLT_MAX, FLT_MAX, FLT_MAX };
		max = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	}

	bool isDefined() const {
		return min.x <= max.x && min.y <= max.y && min.z <= max.z;
	}

	void merge(const NavVec3& point) {
		min = NavVec3::Min(min, point);
		max = NavVec3::Max(max, point);
	}

	void merge(const NavBounds& other) {
		if (!other.isDefined()) return;
		min = NavVec3::Min(min, other.min);
		max = NavVec3::Max(max, other.max);
	}

	bool isInside(const NavVec3& point) const {
		return point.x >= min.x && point.x <= max.x &&
			point.y >= min.y && point.y <= max.y &&
			point.z >= min.z && point.z <= max.z;
	}

	NavVec3 getCenter() const {
		return (min + max) * 0.5f;
	}

	NavBounds transformed(const NavMat4& transform) const {
		if (!isDefined()) return {};
		NavBounds result;
		const NavVec3 corners[8] = {
			{ min.x, min.y, min.z }, { max.x, min.y, min.z },
			{ min.x, max.y, min.z }, { max.x, max.y, min.z },
			{ min.x, min.y, max.z }, { max.x, min.y, max.z },
			{ min.x, max.y, max.z }, { max.x, max.y, max.z }
		};
		for (const auto& c : corners) {
			result.merge(transform ^ c);
		}
		return result;
	}

	float distance(const NavVec3& point) const {
		const NavVec3 closest(
			std::clamp(point.x, min.x, max.x),
			std::clamp(point.y, min.y, max.y),
			std::clamp(point.z, min.z, max.z)
		);
		return (point - closest).length();
	}
};

struct NavMeshSource {
	const float* vertices = nullptr;
	unsigned int vertexCount = 0;
	unsigned int stride = 0;
	const unsigned int* indices = nullptr;
	unsigned int indexCount = 0;
	NavMat4 worldTransform;
	NavBounds worldBounds;

	std::vector<float> ownedVertices;
	std::vector<unsigned int> ownedIndices;

	NavMeshSource() = default;

	NavMeshSource(const NavMeshSource& rhs) {
		*this = rhs;
	}

	NavMeshSource& operator=(const NavMeshSource& rhs) {
		if (this != &rhs) {
			stride = rhs.stride;
			worldTransform = rhs.worldTransform;
			worldBounds = rhs.worldBounds;
			ownedVertices = rhs.ownedVertices;
			ownedIndices = rhs.ownedIndices;

			if (!ownedVertices.empty()) {
				vertices = ownedVertices.data();
				vertexCount = stride > 0 ? static_cast<unsigned int>(ownedVertices.size()) / stride : 0;
			}
			else {
				vertices = rhs.vertices;
				vertexCount = rhs.vertexCount;
			}

			if (!ownedIndices.empty()) {
				indices = ownedIndices.data();
				indexCount = static_cast<unsigned int>(ownedIndices.size());
			}
			else {
				indices = rhs.indices;
				indexCount = rhs.indexCount;
			}
		}
		return *this;
	}

	void copyFromBuffers(const std::vector<float>& vb, const std::vector<unsigned int>& ib, unsigned int vertexStride) {
		ownedVertices = vb;
		ownedIndices = ib;
		stride = vertexStride;
		vertices = ownedVertices.empty() ? nullptr : ownedVertices.data();
		vertexCount = stride > 0 ? static_cast<unsigned int>(ownedVertices.size()) / stride : 0;
		indices = ownedIndices.empty() ? nullptr : ownedIndices.data();
		indexCount = static_cast<unsigned int>(ownedIndices.size());
	}
};

inline unsigned int NavNextPowerOfTwo(unsigned int value) {
	--value;
	value |= value >> 1;
	value |= value >> 2;
	value |= value >> 4;
	value |= value >> 8;
	value |= value >> 16;
	return ++value;
}

inline unsigned int NavLogBaseTwo(unsigned int value) {
	unsigned int ret = 0;
	while (value >>= 1) {
		++ret;
	}
	return ret;
}

inline float NavLerp(float lhs, float rhs, float t) {
	return lhs + (rhs - lhs) * t;
}