#pragma once

#include <utility>
#include "Vector.h"

class Shape;
struct BoundingBox {
	enum Intersection {
		OUTSIDE = 0,
		INTERSECTS,
		INSIDE
	};

	BoundingBox();
	BoundingBox(const Vector3f& min, const Vector3f& max);
	BoundingBox(const Shape& shape);

	BoundingBox(BoundingBox const& rhs);
	BoundingBox(BoundingBox&& source) noexcept;
	BoundingBox& operator=(const BoundingBox& rhs);
	BoundingBox& operator=(BoundingBox&& rhs) noexcept;

	
	Vector3f getSize() const;
	Vector3f getCenter() const;
	Vector3f getHalfSize() const;
	BoundingBox transformed(const Matrix4f& transform) const;
	std::pair<float, float> projected(const Vector3f& axis) const;

	void merge(const BoundingBox& box);
	void merge(const Vector3f& min, const Vector3f& max);

	Vector3f min;
	Vector3f max;
};