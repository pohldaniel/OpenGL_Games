#pragma once

#include <array>
#include "NavTypes.h"

class DynamicNavigationMesh;

class Obstacle {

	friend class DynamicNavigationMesh;

public:
	Obstacle(const NavVec3& position = NavVec3(), float radius = 5.0f, float height = 5.0f);
	virtual ~Obstacle();

	void OnSetEnabled();
	void OnRenderDebug();
	void OnTileAdded(const std::array<int, 2>& tile);

	void setOwnerMesh(DynamicNavigationMesh* ownerMesh);
	void setPosition(const NavVec3& position);
	void setIsEnabled(bool isEnabled);
	void setHeight(float newHeight);
	void setRadius(float newRadius);

	const NavVec3& getPosition() const;
	float getHeight() const;
	float getRadius() const;
	unsigned int getObstacleID() const;
	bool isEnabled() const;

private:
	NavVec3 m_position;
	DynamicNavigationMesh* m_ownerMesh;
	float m_radius;
	float m_height;
	unsigned int m_obstacleId;
	bool m_isEnabled;
};