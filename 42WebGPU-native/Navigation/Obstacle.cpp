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

	const std::array<float, 4> color = { 0.0f, 1.0f, 1.0f, 1.0f };
	const int segments = 16;
	const float twoPi = 6.28318530718f;

	for (int i = 0; i < segments; ++i) {
		const float a0 = (static_cast<float>(i) / segments) * twoPi;
		const float a1 = (static_cast<float>(i + 1) / segments) * twoPi;

		const float x0 = m_position.x + std::cos(a0) * m_radius;
		const float z0 = m_position.z + std::sin(a0) * m_radius;
		const float x1 = m_position.x + std::cos(a1) * m_radius;
		const float z1 = m_position.z + std::sin(a1) * m_radius;

		const std::array<float, 3> b0 = { x0, m_position.y, z0 };
		const std::array<float, 3> b1 = { x1, m_position.y, z1 };
		const std::array<float, 3> t0 = { x0, m_position.y + m_height, z0 };
		const std::array<float, 3> t1 = { x1, m_position.y + m_height, z1 };

		wgpDebugRendererAddLine(b0, b1, color);
		wgpDebugRendererAddLine(t0, t1, color);

		if (i % 4 == 0) {
			wgpDebugRendererAddLine(b0, t0, color);
		}
	}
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