#pragma once

#include <memory>
#include <vector>
#include <utility>

#include "BoundingBox.h"

static const size_t NUM_FRUSTUM_PLANES = 6;
static const size_t NUM_FRUSTUM_VERTICES = 8;
static const size_t NUM_SAT_AXES = 3 + 5 + 3 * 6;

class Frustum;
struct SATData {
	void calculate(const Frustum& frustum);
	Vector3f axes[NUM_SAT_AXES];
	std::pair<float, float> frustumProj[NUM_SAT_AXES];
};

class Frustum {

	friend struct SATData;

public:

	Frustum();
	~Frustum();

	void updatePlane(const Matrix4f& perspective, const Matrix4f& view);
	void updateVertices(const Matrix4f& perspective, const Matrix4f& view);
	void OnRender(const Vector4f& lineColor, const Vector4f& fillColor) const;

	void init();
	bool intersectAABBFrustum(const Vector3f& position, const Vector3f& size);
	unsigned char isInsideMasked(const BoundingBox& box, unsigned char planeMask = 0x3f) const;
	BoundingBox::Intersection isInsideSAT(const BoundingBox& box, const SATData& data) const;
	BoundingBox::Intersection isInsideFast(const BoundingBox& box) const;

	static bool IntersectAABBPlane(const Vector3f& position, const Vector3f& size, const Vector4f& plane);
	SATData m_frustumSATData;

private:

	std::pair<float, float> projected(const Vector3f& axis) const;

	Vector4f m_planes[NUM_FRUSTUM_PLANES];
	unsigned short m_origins[NUM_FRUSTUM_PLANES];
	Vector3f m_vertices[NUM_FRUSTUM_VERTICES];
};