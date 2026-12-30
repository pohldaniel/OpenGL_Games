#include <WebGPU/WgpDebugRenderer.h>
#include "OffMeshConnection.h"

static const float DEFAULT_RADIUS = 1.0f;
static const unsigned char DEFAULT_AREA = 0;
static const unsigned short DEFAULT_MASK_FLAG = 1;

OffMeshConnection::OffMeshConnection() :
	m_startPosition(0.0f, 0.0f, 0.0f),
	m_endPosition(0.0f, 0.0f, 0.0f),
	m_radius(DEFAULT_RADIUS),
	m_bidirectional(true),
	m_areaID(DEFAULT_AREA),
	m_mask(DEFAULT_MASK_FLAG) {
}

OffMeshConnection::OffMeshConnection(const NavVec3& startPos, const NavVec3& endPos, float radius, bool bidirectional, unsigned char areaID, unsigned short mask) :
	m_startPosition(startPos),
	m_endPosition(endPos),
	m_radius(radius),
	m_bidirectional(bidirectional),
	m_areaID(areaID),
	m_mask(mask) {
}

OffMeshConnection::~OffMeshConnection() {
}

void OffMeshConnection::OnRenderDebug() {
	const std::array<float, 4> color = { 0.0f, 1.0f, 0.0f, 1.0f };
	const std::array<float, 3> start = m_startPosition.toArray();
	const std::array<float, 3> end = m_endPosition.toArray();

	wgpDebugRendererAddSphere(start, m_radius, color);
	wgpDebugRendererAddSphere(end, m_radius, color);
	wgpDebugRendererAddLine(start, end, color);
}

const NavVec3& OffMeshConnection::getStartPosition() const {
	return m_startPosition;
}

void OffMeshConnection::setStartPosition(const NavVec3& position) {
	m_startPosition = position;
}

const NavVec3& OffMeshConnection::getEndPosition() const {
	return m_endPosition;
}

void OffMeshConnection::setEndPosition(const NavVec3& position) {
	m_endPosition = position;
}

float OffMeshConnection::getRadius() const {
	return m_radius;
}

void OffMeshConnection::setRadius(float radius) {
	m_radius = radius;
}

bool OffMeshConnection::isBidirectional() const {
	return m_bidirectional;
}

void OffMeshConnection::setBidirectional(bool bidirectional) {
	m_bidirectional = bidirectional;
}

unsigned short OffMeshConnection::getMask() const {
	return m_mask;
}

void OffMeshConnection::setMask(unsigned short newMask) {
	m_mask = newMask;
}

unsigned char OffMeshConnection::getAreaID() const {
	return m_areaID;
}

void OffMeshConnection::setAreaID(unsigned char newAreaID) {
	m_areaID = newAreaID;
}