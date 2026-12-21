#define _USE_MATH_DEFINES
#include <math.h>

#include "Shape.h"
#include "Cube.h"
#include "Sphere.h"
#include "Torus.h"
#include "TorusKnot.h"
#include "Spiral.h"
#include "Quad.h"
#include "Cylinder.h"
#include "Capsule.h"
#include "Segment.h"

Shape::Shape() : m_stride(0u), m_min({ FLT_MAX ,FLT_MAX ,FLT_MAX }), m_max({ FLT_MIN ,FLT_MIN ,FLT_MIN }) {

}

Shape::Shape(std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, unsigned int stride) : m_stride(stride){
	fromBuffer(vertexBuffer, indexBuffer, stride);
}

Shape::Shape(Shape const& rhs) {
	m_vertexBuffer = rhs.m_vertexBuffer;
	m_indexBuffer = rhs.m_indexBuffer;
	m_stride = rhs.m_stride;
	m_min = rhs.m_min;
	m_max = rhs.m_max;
}

Shape::Shape(Shape&& rhs) noexcept {
	m_vertexBuffer = rhs.m_vertexBuffer;
	m_indexBuffer = rhs.m_indexBuffer;
	m_stride = rhs.m_stride;
	m_min = rhs.m_min;
	m_max = rhs.m_max;	
}

Shape& Shape::operator=(const Shape& rhs) {
	m_vertexBuffer = rhs.m_vertexBuffer;
	m_indexBuffer = rhs.m_indexBuffer;
	m_stride = rhs.m_stride;
	m_min = rhs.m_min;
	m_max = rhs.m_max;
	return *this;
}

Shape& Shape::operator=(Shape&& rhs) noexcept {
	m_vertexBuffer = rhs.m_vertexBuffer;
	m_indexBuffer = rhs.m_indexBuffer;
	m_stride = rhs.m_stride;
	m_min = rhs.m_min;
	m_max = rhs.m_max;
	return *this;
}

Shape::~Shape() {

}

void Shape::fromBuffer(const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, unsigned int stride) {
	m_stride = stride;
	
	m_vertexBuffer.reserve(vertexBuffer.size());
	std::copy(vertexBuffer.begin(), vertexBuffer.end(), std::back_inserter(m_vertexBuffer));

	m_indexBuffer.reserve(indexBuffer.size());
	std::copy(indexBuffer.begin(), indexBuffer.end(), std::back_inserter(m_indexBuffer));
	calculateMinMax();
}

void Shape::fromBuffer(const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, unsigned int stride, const std::vector<std::array<float, 4>>& weights, const std::vector<std::array<unsigned int, 4>>& joints) {
	fromBuffer(vertexBuffer, indexBuffer, stride);

	m_weights.reserve(weights.size());
	std::copy(weights.begin(), weights.end(), std::back_inserter(m_weights));

	m_joints.reserve(weights.size());
	std::copy(joints.begin(), joints.end(), std::back_inserter(m_joints));

	calculateMinMax();
}

void Shape::buildCube(const std::array<float, 3>& position, const std::array<float, 3>& size, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Cube::BuildMesh4Q(position, size, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildSphere(const std::array<float, 3>& position, float radius, float randomness, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Sphere::BuildMesh(position, radius, randomness, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildTorus(const std::array<float, 3>& position, float radius, float tubeRadius, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Torus::BuildMesh(position, radius, tubeRadius, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildTorusKnot(const std::array<float, 3>& position, float radius, float tubeRadius, unsigned int p, unsigned int q, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	TorusKnot::BuildMesh(position, radius, tubeRadius, p, q, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildSpiral(const std::array<float, 3>& position, float radius, float tubeRadius, float length, unsigned int numRotations, bool repeatTexture, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Spiral::BuildMesh(position, radius, tubeRadius, length, numRotations, repeatTexture, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildQuadXY(const  std::array<float, 3>& position, const std::array<float, 2>& size, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Quad::BuildMeshXY(position, size, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}
void Shape::buildQuadXZ(const  std::array<float, 3>& position, const std::array<float, 2>& size, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Quad::BuildMeshXZ(position, size, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildCylinder(const std::array<float, 3>& position, float baseRadius, float topRadius, float length, bool bottom, bool top, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Cylinder::BuildMesh(position, baseRadius, topRadius, length, bottom, top, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildCapsule(const std::array<float, 3>& position, float radius, float length, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Capsule::BuildMesh(position, radius, length, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildSegmentXY(const std::array<float, 3>& position, float radius, float startAngle, float endAngle, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Segment::BuildMeshXY(position, radius, startAngle, endAngle, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

void Shape::buildSegmentXZ(const std::array<float, 3>& position, float radius, float startAngle, float endAngle, unsigned int uResolution, unsigned int vResolution, bool generateTexels, bool generateNormals, bool generateTangents) {
	Segment::BuildMeshXZ(position, radius, startAngle, endAngle, uResolution, vResolution, generateTexels, generateNormals, generateTangents, m_vertexBuffer, m_indexBuffer);
	m_stride = 3u + 2u * generateTexels + 3u * generateNormals + 6u * generateTangents;
	calculateMinMax();
}

const std::vector<float>& Shape::getVertexBuffer() const {
	return m_vertexBuffer;
}

const std::vector<unsigned int>& Shape::getIndexBuffer() const {
	return m_indexBuffer;
}

const std::vector<std::array<unsigned int, 4>>& Shape::getJoints() const {
	return m_joints;
}

const std::vector<std::array<float, 4>>& Shape::getWeights() const {
	return m_weights;
}

unsigned int Shape::getStride() const {
	return m_stride;
}

const std::array<float, 3>& Shape::getMin() const {
	return m_min;
}

const std::array<float, 3>& Shape::getMax() const {
	return m_max;
}

std::vector<float>& Shape::vertexBuffer() const {
	return m_vertexBuffer;
}

std::vector<unsigned int>& Shape::indexBuffer() const {
	return m_indexBuffer;
}

std::vector<std::array<unsigned int, 4>>& Shape::joints() const {
	return m_joints;
}

std::vector<std::array<float, 4>>& Shape::weights() const {
	return m_weights;
}

void Shape::flatShading() {
	if (m_stride < 6u)
		return;

	std::vector<unsigned int> indexBuffer;
	std::vector<float> vertexBuffer;

	size_t elements = m_indexBuffer.size();
	vertexBuffer.resize(elements * m_stride);
	indexBuffer.resize(elements);

	for (size_t i = 0; i < elements; ++i) {
		size_t src_off = m_indexBuffer[i] * m_stride;
		size_t dst_off = i * m_stride;
		for (uint32_t j = 0; j < m_stride; ++j) {
			vertexBuffer[dst_off + j] = m_vertexBuffer[src_off + j];
		}
		indexBuffer[i] = static_cast<unsigned int>(i);
	}

	for (size_t i = 0; i < vertexBuffer.size() / m_stride; i = i + 3) {
		float* v0 = &vertexBuffer[i * m_stride];
		float* v1 = &vertexBuffer[(i + 1) * m_stride];
		float* v2 = &vertexBuffer[(i + 2) * m_stride];

		std::array<float, 3> e0 = Normalize({ v0[0] - v1[0], v0[1] - v1[1], v0[2] - v1[2] });
		std::array<float, 3> e1 = Normalize({ v0[0] - v2[0], v0[1] - v2[1], v0[2] - v2[2] });
		std::array<float, 3> n = Cross(e0, e1);
		
		size_t offset = m_stride == 6u ? 3u : m_stride >= 8u ? 5u : 0u;

		v0[offset    ] = n[0];
		v0[offset + 1] = n[1];
		v0[offset + 2] = n[2];
		v1[offset    ] = n[0];
		v1[offset + 1] = n[1];
		v1[offset + 2] = n[2];
		v2[offset    ] = n[0];
		v2[offset + 1] = n[1];
		v2[offset + 2] = n[2];
	}

	m_vertexBuffer.clear();
	m_vertexBuffer.shrink_to_fit();
	copy(vertexBuffer.begin(), vertexBuffer.end(), back_inserter(m_vertexBuffer));

	m_indexBuffer.clear();
	m_indexBuffer.shrink_to_fit();
	copy(indexBuffer.begin(), indexBuffer.end(), back_inserter(m_indexBuffer));
}

void Shape::rewind() {
	Shape::Rewind(m_indexBuffer);
}

void Shape::flipNormal() {
	Shape::FlipNormal(m_vertexBuffer, m_stride);
}

void Shape::scale(float sx, float sy, float sz) {
	Shape::Scale(sx, sy, sz, m_vertexBuffer, m_stride);
}

void Shape::scale(float s) {
	scale(s, s, s);
}

void Shape::rotate(float pitch, float yaw, float roll) {
	Shape::Rotate(pitch * (M_PI / 180.0f), yaw * (M_PI / 180.0f), roll * (M_PI / 180.0f), m_vertexBuffer, m_stride);
}

void Shape::translate(float dx, float dy, float dz) {
	Shape::Translate(dx, dy, dz, m_vertexBuffer, m_stride);
}

void Shape::calculateMinMax() {
	Shape::CalculateMinMax(m_vertexBuffer, m_stride, m_min, m_max);
}

void Shape::Rewind(std::vector<unsigned int>& indexBuffer) {
	for (unsigned int i = 0; i < indexBuffer.size(); i = i + 3) {
		unsigned int index2 = indexBuffer[i + 1];
		indexBuffer[i + 1] = indexBuffer[i + 2];
		indexBuffer[i + 2] = index2;
	}
}

void Shape::FlipNormal(std::vector<float>& vertexBuffer, unsigned int stride) {
	if (stride < 6u)
		return;

	if (stride == 6u) {
		for (size_t i = 0; i < vertexBuffer.size() / stride; ++i) {
			vertexBuffer[i * stride + 3] = -vertexBuffer[i * stride + 3];
			vertexBuffer[i * stride + 4] = -vertexBuffer[i * stride + 4];
			vertexBuffer[i * stride + 5] = -vertexBuffer[i * stride + 5];
		}
	}else {
		for (size_t i = 0; i < vertexBuffer.size() / stride; ++i) {
			vertexBuffer[i * stride + 5] = -vertexBuffer[i * stride + 5];
			vertexBuffer[i * stride + 6] = -vertexBuffer[i * stride + 6];
			vertexBuffer[i * stride + 7] = -vertexBuffer[i * stride + 7];
		}
	}
}

void Shape::Scale(float sx, float sy, float sz, std::vector<float>& vertexBuffer, unsigned int stride) {
	for (size_t i = 0; i < vertexBuffer.size(); i = i + stride) {
		vertexBuffer[i] *= sx;
		vertexBuffer[i + 1u] *= sy;
		vertexBuffer[i + 2u] *= sz;
	}
}

void Shape::Rotate(float pitchR, float yawR, float rollR, std::vector<float>& vertexBuffer, unsigned int stride) {
	float cosY = cosf(yawR);
	float cosP = cosf(pitchR);
	float cosR = cosf(rollR);
	float sinY = sinf(yawR);
	float sinP = sinf(pitchR);
	float sinR = sinf(rollR);

	float mtx00 = cosR * cosY - sinR * sinP * sinY;
	float mtx01 = sinR * cosY + cosR * sinP * sinY;
	float mtx02 = -cosP * sinY;

	float mtx10 = -sinR * cosP;
	float mtx11 = cosR * cosP;
	float mtx12 = sinP;

	float mtx20 = cosR * sinY + sinR * sinP * cosY;
	float mtx21 = sinR * sinY - cosR * sinP * cosY;
	float mtx22 = cosP * cosY;

	for (size_t i = 0; i < vertexBuffer.size(); i = i + stride) {
		float x = mtx00 * vertexBuffer[i] + mtx01 * vertexBuffer[i + 1u] + mtx02 * vertexBuffer[i + 2u];
		float y = mtx10 * vertexBuffer[i] + mtx11 * vertexBuffer[i + 1u] + mtx12 * vertexBuffer[i + 2u];
		float z = mtx20 * vertexBuffer[i] + mtx21 * vertexBuffer[i + 1u] + mtx22 * vertexBuffer[i + 2u];

		vertexBuffer[i] = x;
		vertexBuffer[i + 1u] = y;
		vertexBuffer[i + 2u] = z;

		if (stride >= 6u) {
			x = mtx00 * vertexBuffer[i + 5u] + mtx01 * vertexBuffer[i + 6u] + mtx02 * vertexBuffer[i + 7u];
			y = mtx10 * vertexBuffer[i + 5u] + mtx11 * vertexBuffer[i + 6u] + mtx12 * vertexBuffer[i + 7u];
			z = mtx20 * vertexBuffer[i + 5u] + mtx21 * vertexBuffer[i + 6u] + mtx22 * vertexBuffer[i + 7u];
			vertexBuffer[i + 5u] = x;
			vertexBuffer[i + 6u] = y;
			vertexBuffer[i + 7u] = z;
		}

		if (stride >= 14u) {
			x = mtx00 * vertexBuffer[i + 8u] + mtx01 * vertexBuffer[i + 9u] + mtx02 * vertexBuffer[i + 10u];
			y = mtx10 * vertexBuffer[i + 8u] + mtx11 * vertexBuffer[i + 9u] + mtx12 * vertexBuffer[i + 10u];
			z = mtx20 * vertexBuffer[i + 8u] + mtx21 * vertexBuffer[i + 9u] + mtx22 * vertexBuffer[i + 10u];
			vertexBuffer[i + 8u] = x;
			vertexBuffer[i + 9u] = y;
			vertexBuffer[i + 10u] = z;

			x = mtx00 * vertexBuffer[i + 11u] + mtx01 * vertexBuffer[i + 12u] + mtx02 * vertexBuffer[i + 13u];
			y = mtx10 * vertexBuffer[i + 11u] + mtx11 * vertexBuffer[i + 12u] + mtx12 * vertexBuffer[i + 13u];
			z = mtx20 * vertexBuffer[i + 11u] + mtx21 * vertexBuffer[i + 12u] + mtx22 * vertexBuffer[i + 13u];
			vertexBuffer[i + 11u] = x;
			vertexBuffer[i + 12u] = y;
			vertexBuffer[i + 13u] = z;
		}
	}
}

void Shape::Translate(float dx, float dy, float dz, std::vector<float>& vertexBuffer, unsigned int stride) {
	for (size_t i = 0; i < vertexBuffer.size(); i = i + stride) {
		vertexBuffer[i] += dx;
		vertexBuffer[i + 1u] += dy;
		vertexBuffer[i + 2u] += dz;
	}
}

void Shape::CalculateMinMax(const std::vector<float>& vertexBuffer, unsigned int stride, std::array<float, 3>& min, std::array<float, 3>& max) {
	float xmin = FLT_MAX, ymin = FLT_MAX, zmin = FLT_MAX;
	float xmax = -FLT_MAX, ymax = -FLT_MAX, zmax = -FLT_MAX;

	for (size_t i = 0; i < vertexBuffer.size(); i = i + stride) {
		xmin = (std::min)(vertexBuffer[i], xmin);
		ymin = (std::min)(vertexBuffer[i + 1u], ymin);
		zmin = (std::min)(vertexBuffer[i + 2u], zmin);

		xmax = (std::max)(vertexBuffer[i], xmax);
		ymax = (std::max)(vertexBuffer[i + 1u], ymax);
		zmax = (std::max)(vertexBuffer[i + 2u], zmax);
	}

	min = { xmin, ymin, zmin };
	max = { xmax, ymax, zmax };
}

std::array<float, 3> Shape::Normalize(const std::array<float, 3>& v) {
	float length = sqrtf((v[0] * v[0]) + (v[1] * v[1]) + (v[2] * v[2]));
	float invMag = length != 0.0f ? 1.0f / length : 1.0f;
	return { v[0] * invMag, v[1] * invMag, v[2] * invMag };
}

std::array<float, 3> Shape::Cross(const std::array<float, 3>& p, const std::array<float, 3>& q) {
	return { (p[1] * q[2]) - (p[2] * q[1]),
			 (p[2] * q[0]) - (p[0] * q[2]),
			 (p[0] * q[1]) - (p[1] * q[0]) };
}