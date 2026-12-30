#pragma once

#include <utility>
#include "Vector.h"

struct BoundingBox {
	enum Intersection {
		OUTSIDE = 0,
		INTERSECTS,
		INSIDE
	};

	BoundingBox();
	BoundingBox(const Vector3f& min, const Vector3f& max);

	BoundingBox(BoundingBox const& rhs);
	BoundingBox(BoundingBox&& source) noexcept;
	BoundingBox& operator=(const BoundingBox& rhs);
	BoundingBox& operator=(BoundingBox&& rhs) noexcept;

	Vector3f getSize() const;
	Vector3f getCenter() const;
	Vector3f getHalfSize() const;
	BoundingBox transformed(const Matrix4f& transform) const;
	std::pair<float, float> projected(const Vector3f& axis) const;
	Intersection isInside(const BoundingBox& box) const;
	Intersection isInside(const Vector3f& point) const;
	Intersection isInsideFast(const BoundingBox& box) const;
	void define(const Vector3f& point);

	void merge(const Vector3f& min, const Vector3f& max);
	void merge(const BoundingBox& box);
	void merge(const Vector3f& point);
	void merge(const Vector4f& point);

	void inflate(float amount);
	void deflate(float amount);

	void reset();

	Vector3f min;
	Vector3f max;
};