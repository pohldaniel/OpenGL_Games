#include <cmath>
#include <WebGPU/WgpDebugRenderer.h>
#include "Obstacle.h"
#include "DynamicNavigationMesh.h"

Obstacle::Obstacle(const NavVec3& position, float radius, float height) :
	m_position(position),
	m_ownerMesh(nullptr),
	m_radius(radius),
	m_height(height),
	m_obstacleId(0),
	m_isEnabled(true) {
}

Obstacle::~Obstacle() {
	if (m_obstacleId > 0 && m_ownerMesh) {
		m_ownerMesh->removeObstacle(this);
	}
	m_ownerMesh = nullptr;
}

void Obstacle::setOwnerMesh(DynamicNavigationMesh* ownerMesh) {
	m_ownerMesh = ownerMesh;
}

void Obstacle::setPosition(const NavVec3& position) {
	if (m_position != position) {
		m_position = position;
		if (m_ownerMesh && m_isEnabled) {
			m_ownerMesh->obstacleChanged(this);
		}
	}
}

void Obstacle::setIsEnabled(bool isEnabled) {
	if (m_isEnabled != isEnabled) {
		m_isEnabled = isEnabled;
		OnSetEnabled();
	}
}

void Obstacle::OnSetEnabled() {
	if (m_ownerMesh) {
		if (m_isEnabled) {
			m_ownerMesh->addObstacle(this);
		}
		else {
			m_ownerMesh->removeObstacle(this);
		}
	}
}

void Obstacle::setHeight(float newHeight) {
	m_height = newHeight;
	if (m_ownerMesh && m_isEnabled) {
		m_ownerMesh->obstacleChanged(this);
	}
}

void Obstacle::setRadius(float newRadius) {
	m_radius = newRadius;
	if (m_ownerMesh && m_isEnabled) {
		m_ownerMesh->obstacleChanged(this);
	}
}

void Obstacle::OnRenderDebug() {
	if (!m_isEnabled) {
		return;
	}
	wgpDebugRendererAddCylinder(m_position.toArray(), m_radius, m_height, { 0.0f, 1.0f, 1.0f, 1.0f });
}

void Obstacle::OnTileAdded(const std::array<int, 2>& tile) {
	if (m_isEnabled && m_ownerMesh && m_ownerMesh->isObstacleInTile(this, tile)) {
		m_ownerMesh->obstacleChanged(this);
	}
}

const NavVec3& Obstacle::getPosition() const {
	return m_position;
}

float Obstacle::getHeight() const {
	return m_height;
}

float Obstacle::getRadius() const {
	return m_radius;
}

unsigned int Obstacle::getObstacleID() const {
	return m_obstacleId;
}

bool Obstacle::isEnabled() const {
	return m_isEnabled;
}