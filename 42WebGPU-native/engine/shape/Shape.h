#pragma once

#include <vector>
#include <array>
#include <iterator>

class Shape {

public:

	Shape();
	Shape(std::vector<float>& vertexBuffer, std::vector<unsigned int>& indexBuffer, unsigned int stride);
	Shape(Shape const& rhs);
	Shape(Shape&& rhs) noexcept;
	Shape& operator=(const Shape& rhs);
	Shape& operator=(Shape&& rhs) noexcept;
	~Shape();

	void fromBuffer(const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, unsigned int stride);
	void fromBuffer(const std::vector<float>& vertexBuffer, const std::vector<unsigned int>& indexBuffer, unsigned int stride, const std::vector<std::array<float, 4>>& weights, const std::vector<std::array<unsigned int, 4>>& joints);

	void buildCube(const std::array<float, 3>& position = { -1.0f, -1.0f, -1.0f }, const std::array<float, 3>& size = { 2.0f, 2.0f, 2.0f }, unsigned int uResolution = 1u, unsigned int vResolution = 1u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildSphere(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float radius = 1.0f, float randomness = 0.0f, unsigned int uResolution = 49u, unsigned int vResolution = 49u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildTorus(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float radius = 0.5f, float tubeRadius = 0.25f, unsigned int uResolution = 49u, unsigned int vResolution = 49u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildTorusKnot(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float radius = 1.0f, float tubeRadius = 0.4f, unsigned int p = 2u, unsigned int q = 3u, unsigned int uResolution = 100u, unsigned int vResolution = 16u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildSpiral(const std::array<float, 3>& position = { 0.0f, -0.75f, 0.0f }, float radius = 0.5f, float tubeRadius = 0.25f, float length = 1.5f, unsigned int numRotations = 2u, bool repeatTexture = true, unsigned int uResolution = 49u, unsigned int vResolution = 49u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildQuadXY(const  std::array<float, 3>& position = { -1.0f, -1.0f, 0.0f }, const std::array<float, 2>& size = { 2.0f, 2.0f }, unsigned int uResolution = 1u, unsigned int vResolution = 1u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildQuadXZ(const  std::array<float, 3>& position = { -1.0f, 0.0f, -1.0f }, const std::array<float, 2>& size = { 2.0f, 2.0f }, unsigned int uResolution = 1u, unsigned int vResolution = 1u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildCylinder(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float baseRadius = 1.0f, float topRadius = 1.0f, float length = 1.0f, bool bottom = true, bool top = true, unsigned int uResolution = 10u, unsigned int vResolution = 10u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildCapsule(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float radius = 1.0f, float length = 1.0f, unsigned int uResolution = 20u, unsigned int vResolution = 20u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildSegmentXY(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float radius = 1.0f, float startAngle = 0.0f, float endAngle = 360.0f, unsigned int uResolution = 0u, unsigned int vResolution = 10u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);
	void buildSegmentXZ(const std::array<float, 3>& position = { 0.0f, 0.0f, 0.0f }, float radius = 1.0f, float startAngle = 0.0f, float endAngle = 360.0f, unsigned int uResolution = 0u, unsigned int vResolution = 10u, bool generateTexels = true, bool generateNormals = true, bool generateTangents = false);

	const std::vector<float>& getVertexBuffer() const;
	const std::vector<unsigned int>& getIndexBuffer() const;
	const std::vector<std::array<unsigned int, 4>>& getJoints() const;
	const std::vector<std::array<float, 4>>& getWeights() const;
	unsigned int getStride() const;
	const std::array<float, 3>& getMin() const;
	const std::array<float, 3>& getMax() const;

	std::vector<float>& vertexBuffer() const;
	std::vector<unsigned int>& indexBuffer() const;
	std::vector<std::array<unsigned int, 4>>& joints() const;
	std::vector<std::array<float, 4>>& weights() const;

	void flatShading();
	void rewind();
	void flipNormal();
	void scale(float sx, float sy, float sz);
	void scale(float s);
	void rotate(float pitch, float yaw, float roll);
	void translate(float dx, float dy, float dz);
	void calculateMinMax();
			
private:

	mutable std::vector<unsigned int> m_indexBuffer;
	mutable std::vector<float> m_vertexBuffer;
	mutable std::vector<std::array<unsigned int, 4>> m_joints;
	mutable std::vector<std::array<float, 4>> m_weights;
	unsigned int m_stride;
	std::array<float, 3> m_min;
	std::array<float, 3> m_max;

	static void Rewind(std::vector<unsigned int>& indexBuffer);
	static void FlipNormal(std::vector<float>& vertexBuffer, unsigned int stride);
	static void Scale(float sx, float sy, float sz, std::vector<float>& vertexBuffer, unsigned int stride);
	static void Rotate(float pitchR, float yawR, float rollR, std::vector<float>& vertexBuffer, unsigned int stride);
	static void Translate(float dx, float dy, float dz, std::vector<float>& vertexBuffer, unsigned int stride);
	static void CalculateMinMax(const std::vector<float>& vertexBuffer, unsigned int stride, std::array<float, 3>& min, std::array<float, 3>& max);

	static std::array<float, 3> Normalize(const std::array<float, 3>& v);
	static std::array<float, 3> Cross(const std::array<float, 3>& p, const std::array<float, 3>& q);
};