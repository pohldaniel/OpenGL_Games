#include <array>
#include <WebGPU/WgpDebugRenderer.h>
#include "Frustum.h"

void SATData::calculate(const Frustum& frustum) {
	size_t idx = 0;
	axes[idx++] = Vector3f::RIGHT;
	axes[idx++] = Vector3f::UP;
	axes[idx++] = Vector3f::FORWARD;

	for (size_t i = 1; i < 6; ++i)
		axes[idx++] = frustum.m_planes[i];

	Vector3f frustumEdges[6] = {
		frustum.m_vertices[0] - frustum.m_vertices[3],
		frustum.m_vertices[0] - frustum.m_vertices[1],
		frustum.m_vertices[4] - frustum.m_vertices[0],
		frustum.m_vertices[5] - frustum.m_vertices[1],
		frustum.m_vertices[6] - frustum.m_vertices[2],
		frustum.m_vertices[7] - frustum.m_vertices[3]
	};

	for (size_t i = 0; i < 3; ++i) {
		for (size_t j = 0; j < 6; ++j)
			axes[idx++] = Vector3f::Cross(axes[i], frustumEdges[j]);
	}

	for (size_t i = 0; i < NUM_SAT_AXES; ++i)
		frustumProj[i] = frustum.projected(axes[i]);
}

Frustum::Frustum() {

}

Frustum::~Frustum() {

}

void Frustum::updatePlane(const Matrix4f& perspective, const Matrix4f& view) {
	Matrix4f mvp = perspective * view;
	float inset = 1.0f;

	//Near
	m_planes[0][0] = mvp[0][2];
	m_planes[0][1] = mvp[1][2];
	m_planes[0][2] = mvp[2][2];
	m_planes[0][3] = mvp[3][2] * inset;

	//Left
	m_planes[1][0] = mvp[0][3] + mvp[0][0];
	m_planes[1][1] = mvp[1][3] + mvp[1][0];
	m_planes[1][2] = mvp[2][3] + mvp[2][0];
	m_planes[1][3] = (mvp[3][3] + mvp[3][0]) * inset;

	//Right
	m_planes[2][0] = mvp[0][3] - mvp[0][0];
	m_planes[2][1] = mvp[1][3] - mvp[1][0];
	m_planes[2][2] = mvp[2][3] - mvp[2][0];
	m_planes[2][3] = (mvp[3][3] - mvp[3][0]) * inset;

	//Top
	m_planes[3][0] = mvp[0][3] - mvp[0][1];
	m_planes[3][1] = mvp[1][3] - mvp[1][1];
	m_planes[3][2] = mvp[2][3] - mvp[2][1];
	m_planes[3][3] = (mvp[3][3] - mvp[3][1]) * inset;

	//Bottom
	m_planes[4][0] = mvp[0][3] + mvp[0][1];
	m_planes[4][1] = mvp[1][3] + mvp[1][1];
	m_planes[4][2] = mvp[2][3] + mvp[2][1];
	m_planes[4][3] = (mvp[3][3] + mvp[3][1]) * inset;

	//Far
	m_planes[5][0] = mvp[0][3] - mvp[0][2];
	m_planes[5][1] = mvp[1][3] - mvp[1][2];
	m_planes[5][2] = mvp[2][3] - mvp[2][2];
	m_planes[5][3] = (mvp[3][3] - mvp[3][2]) * inset;
}

void Frustum::updateVertices(const Matrix4f& perspective, const Matrix4f& view) {
	float aspect = perspective[1][1] / perspective[0][0];
	float halfViewSize = 1.0f / perspective[1][1];

	float near = perspective[3][2] / perspective[2][2];
	float far = perspective[3][2] / (perspective[2][2] + 1.0f);

	float heightNear = halfViewSize * std::abs(near);
	float widthNear = heightNear * aspect;

	float heightFar = halfViewSize * std::abs(far);
	float widthFar = heightFar * aspect;

	Matrix4f world = Matrix4f::ViewToWorldMatrix(view);
	m_vertices[0] = world ^ Vector4f(widthNear, heightNear, near, 1.0f);
	m_vertices[1] = world ^ Vector4f(widthNear, -heightNear, near, 1.0f);
	m_vertices[2] = world ^ Vector4f(-widthNear, -heightNear, near, 1.0f);
	m_vertices[3] = world ^ Vector4f(-widthNear, heightNear, near, 1.0f);

	m_vertices[4] = world ^ Vector4f(widthFar, heightFar, far, 1.0f);
	m_vertices[5] = world ^ Vector4f(widthFar, -heightFar, far, 1.0f);
	m_vertices[6] = world ^ Vector4f(-widthFar, -heightFar, far, 1.0f);
	m_vertices[7] = world ^ Vector4f(-widthFar, heightFar, far, 1.0f);
}

void Frustum::OnRender(const Vector4f& lineColor, const Vector4f& fillColor) const {
	std::array<float, 4> lCol = {lineColor[0], lineColor[1], lineColor[2], lineColor[3]};
	std::array<float, 4> fCol = { fillColor[0], fillColor[1], fillColor[2], fillColor[3] };

	wgpDebugRendererAddLine(m_vertices[0], m_vertices[1], lCol);
	wgpDebugRendererAddLine(m_vertices[1], m_vertices[2], lCol);
	wgpDebugRendererAddLine(m_vertices[2], m_vertices[3], lCol);
	wgpDebugRendererAddLine(m_vertices[3], m_vertices[0], lCol);

	wgpDebugRendererAddLine(m_vertices[4], m_vertices[5], lCol);
	wgpDebugRendererAddLine(m_vertices[5], m_vertices[6], lCol);
	wgpDebugRendererAddLine(m_vertices[6], m_vertices[7], lCol);
	wgpDebugRendererAddLine(m_vertices[7], m_vertices[4], lCol);

	wgpDebugRendererAddLine(m_vertices[0], m_vertices[4], lCol);
	wgpDebugRendererAddLine(m_vertices[1], m_vertices[5], lCol);
	wgpDebugRendererAddLine(m_vertices[2], m_vertices[6], lCol);
	wgpDebugRendererAddLine(m_vertices[3], m_vertices[7], lCol);

	auto addQuad = [&](int a, int b, int c, int d) {
		wgpDebugRendererAddTriangle(m_vertices[a], m_vertices[b], m_vertices[c], fCol);
		wgpDebugRendererAddTriangle(m_vertices[a], m_vertices[c], m_vertices[d], fCol);
	};
	addQuad(0, 1, 2, 3);
	addQuad(4, 7, 6, 5);
	addQuad(1, 2, 6, 5);
	addQuad(0, 4, 7, 3);
	addQuad(0, 1, 5, 4);
	addQuad(2, 3, 7, 6);
}

bool Frustum::intersectAABBFrustum(const Vector3f& position, const Vector3f& size) {
	Vector3f max = position + size;
	Vector3f min = position;

	for (int i = 0; i < 6; i++) {
		int out = 0;
		out += ((Vector4f::Dot(m_planes[i], Vector4f(min[0], min[1], min[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(max[0], min[1], min[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(min[0], max[1], min[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(max[0], max[1], min[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(min[0], min[1], max[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(max[0], min[1], max[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(min[0], max[1], max[2], 1.0f)) < 0.0) ? 1 : 0);
		out += ((Vector4f::Dot(m_planes[i], Vector4f(max[0], max[1], max[2], 1.0f)) < 0.0) ? 1 : 0);
		if (out == 8) return false;
	}

	return true;
}

bool Frustum::IntersectAABBPlane(const Vector3f& position, const Vector3f& size, const Vector4f& plane) {

	Vector3f extents = size * 0.5f;
	Vector3f center = position + extents;

	float r = extents[0] * abs(plane[0]) + extents[1] * abs(plane[1]) + extents[2] * abs(plane[2]);
	float s = Vector4f::Dot(plane, center) - plane[3];
	return abs(s) <= r;
}

unsigned char Frustum::isInsideMasked(const BoundingBox& box, unsigned char planeMask) const {
	Vector3f center = box.getCenter();
	Vector3f edge = center - box.min;

	for (size_t i = 0; i < NUM_FRUSTUM_PLANES; ++i) {
		unsigned char bit = 1 << i;

		if (planeMask & bit) {
			const Vector4f& plane = m_planes[i];
			float dist = Vector4f::Dot(m_planes[i], center) + plane[3];
			float absDist = Vector4f::DotAbs(m_planes[i], edge);

			if (dist < -absDist)
				return 0xff;
			else if (dist >= absDist)
				planeMask &= ~bit;
		}
	}

	return planeMask;
}

BoundingBox::Intersection Frustum::isInsideFast(const BoundingBox& box) const {
	Vector3f center = box.getCenter();
	Vector3f edge = center - box.min;

	for (size_t i = 0; i < NUM_FRUSTUM_PLANES; ++i) {
		const Vector4f& plane = m_planes[i];
		float dist = Vector4f::Dot(m_planes[i], center) + plane[3];
		float absDist = Vector4f::DotAbs(m_planes[i], edge);

		if (dist < -absDist)
			return BoundingBox::OUTSIDE;
	}

	return BoundingBox::INSIDE;
}

std::pair<float, float> Frustum::projected(const Vector3f& axis) const {
	std::pair<float, float> ret;
	ret.first = ret.second = Vector3f::Dot(axis, m_vertices[0]);

	for (size_t i = 1; i < NUM_FRUSTUM_VERTICES; ++i) {
		float proj = Vector3f::Dot(axis, m_vertices[i]);
		ret.first = std::min(proj, ret.first);
		ret.second = std::max(proj, ret.second);
	}
	return ret;
}

BoundingBox::Intersection Frustum::isInsideSAT(const BoundingBox& box, const SATData& data) const {
	for (size_t i = 0; i < NUM_SAT_AXES; ++i) {
		std::pair<float, float> boxProj = box.projected(data.axes[i]);
		if (data.frustumProj[i].second < boxProj.first || boxProj.second < data.frustumProj[i].first)
			return BoundingBox::OUTSIDE;
	}

	return BoundingBox::INSIDE;
}