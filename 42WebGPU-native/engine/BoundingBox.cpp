#include "BoundingBox.h"

BoundingBox::BoundingBox() : min(Vector3f(FLT_MAX, FLT_MAX, FLT_MAX)), max(Vector3f(-FLT_MAX, -FLT_MAX, -FLT_MAX)) {

}

BoundingBox::BoundingBox(const Vector3f& min, const Vector3f& max) : min(min), max(max) {

}

BoundingBox::BoundingBox(BoundingBox const& rhs) : min(rhs.min), max(rhs.max) {

}

BoundingBox::BoundingBox(BoundingBox&& rhs) noexcept : min(rhs.min), max(rhs.max) {

}

BoundingBox& BoundingBox::operator=(const BoundingBox& rhs) {
	min = rhs.min;
	max = rhs.max;
	return *this;
}

BoundingBox& BoundingBox::operator=(BoundingBox&& rhs) noexcept {
	min = rhs.min;
	max = rhs.max;
	return *this;
}

Vector3f BoundingBox::getSize() const {
	return max - min;
}

Vector3f BoundingBox::getCenter() const {
	return (max + min) * 0.5f;
}

Vector3f BoundingBox::getHalfSize() const {
	return (max - min) * 0.5f;
}

BoundingBox BoundingBox::transformed(const Matrix4f& transform) const {
	Vector3f center = getCenter();
	Vector3f edge = max - center;
	Vector3f _center = transform ^ center;
	Vector3f _edge(
		std::fabs(transform[0][0]) * edge[0] + std::fabs(transform[1][0]) * edge[1] + std::fabs(transform[2][0]) * edge[2],
		std::fabs(transform[0][1]) * edge[0] + std::fabs(transform[1][1]) * edge[1] + std::fabs(transform[2][1]) * edge[2],
		std::fabs(transform[0][2]) * edge[0] + std::fabs(transform[1][2]) * edge[1] + std::fabs(transform[2][2]) * edge[2]
	);
	return BoundingBox(_center - _edge, _center + _edge);
}

std::pair<float, float> BoundingBox::projected(const Vector3f& axis) const {
	Vector3f center = getCenter();
	Vector3f edge = max - center;
	float centerProj = Vector3f::Dot(axis, center);
	float edgeProj = std::fabs(Vector3f::DotAbs(axis, edge));
	return std::make_pair(centerProj - edgeProj, centerProj + edgeProj);
}

void BoundingBox::merge(const BoundingBox& box) {

	if (min[0] > max[0]) {
		min = box.min;
		max = box.max;
		return;
	}

	if (box.min[0] < min[0])
		min[0] = box.min[0];
	if (box.min[1] < min[1])
		min[1] = box.min[1];
	if (box.min[2] < min[2])
		min[2] = box.min[2];
	if (box.max[0] > max[0])
		max[0] = box.max[0];
	if (box.max[1] > max[1])
		max[1] = box.max[1];
	if (box.max[2] > max[2])
		max[2] = box.max[2];
}

void BoundingBox::merge(const Vector3f& _min, const Vector3f& _max) {
	if (min[0] > max[0]) {
		min = _min;
		max = _max;
		return;
	}

	if (_min[0] < min[0])
		min[0] = _min[0];
	if (_min[1] < min[1])
		min[1] = _min[1];
	if (_min[2] < min[2])
		min[2] = _min[2];
	if (_max[0] > max[0])
		max[0] = _max[0];
	if (_max[1] > max[1])
		max[1] = _max[1];
	if (_max[2] > max[2])
		max[2] = _max[2];
}

void BoundingBox::merge(const Vector3f& point) {
	if (min[0] > max[0]) {
		min = point;
		max = point;
		return;
	}

	if (point[0] < min[0])
		min[0] = point[0];
	if (point[1] < min[1])
		min[1] = point[1];
	if (point[2] < min[2])
		min[2] = point[2];
	if (point[0] > max[0])
		max[0] = point[0];
	if (point[1] > max[1])
		max[1] = point[1];
	if (point[2] > max[2])
		max[2] = point[2];
}

BoundingBox::Intersection BoundingBox::isInside(const BoundingBox& box) const {
	if (box.max[0] < min[0] || box.min[0] > max[0] || box.max[1] < min[1] || box.min[1] > max[1] ||
		box.max[2] < min[2] || box.min[2] > max[2])
		return OUTSIDE;
	else if (box.min[0] < min[0] || box.max[0] > max[0] || box.min[1] < min[1] || box.max[1] > max[1] ||
		box.min[2] < min[2] || box.max[2] > max[2])
		return INTERSECTS;
	else
		return INSIDE;
}

BoundingBox::Intersection BoundingBox::isInside(const Vector3f& point) const {
	if (point[0] < min[0] || point[0] > max[0] || point[1] < min[1] || point[1] > max[1] ||
		point[2] < min[2] || point[2] > max[2])
		return OUTSIDE;
	else
		return INSIDE;
}

void BoundingBox::define(const Vector3f& point) {
	min = max = point;
}