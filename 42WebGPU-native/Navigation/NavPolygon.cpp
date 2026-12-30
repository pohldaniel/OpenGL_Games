#include <iostream>
#include <WebGPU/WgpDebugRenderer.h>

#include "NavPolygon.h"

NavPolygon::NavPolygon() :
	m_areaID(0u),
	m_isEnabled(true),
	m_minY(0.0f),
	m_maxY(0.0f)
{

}

NavPolygon::NavPolygon(NavPolygon const& rhs) : 
	m_areaID(rhs.m_areaID), 
	m_isEnabled(rhs.m_isEnabled),
	m_verts(rhs.m_verts),
	m_minY(rhs.m_minY),
	m_maxY(rhs.m_maxY),
	m_boundingBox(rhs.m_boundingBox){
}

NavPolygon::NavPolygon(NavPolygon&& rhs) noexcept :
	m_areaID(rhs.m_areaID),
	m_isEnabled(rhs.m_isEnabled),
	m_verts(rhs.m_verts),
	m_minY(rhs.m_minY),
	m_maxY(rhs.m_maxY),
	m_boundingBox(rhs.m_boundingBox) {
}

NavPolygon& NavPolygon::operator=(const NavPolygon& rhs) {
	m_areaID = rhs.m_areaID;
	m_isEnabled = rhs.m_isEnabled;
	m_verts = rhs.m_verts;
	m_minY = rhs.m_minY;
	m_maxY = rhs.m_maxY;
	m_boundingBox = rhs.m_boundingBox;
	return *this;
}

NavPolygon& NavPolygon::operator=(NavPolygon&& rhs) noexcept {
	m_areaID = rhs.m_areaID;
	m_isEnabled = rhs.m_isEnabled;
	m_verts = rhs.m_verts;
	m_minY = rhs.m_minY;
	m_maxY = rhs.m_maxY;
	m_boundingBox = rhs.m_boundingBox;
	return *this;
}

NavPolygon::~NavPolygon(){
}

void NavPolygon::OnRenderDebug() const {
	if (m_verts.size() < 2) {
		return;
	}

	const std::array<float, 4> color = { 0.0f, 1.0f, 0.0f, 1.0f };

	for (size_t i = 0; i < m_verts.size(); ++i) {
		const NavVec3& current = m_verts[i];
		const NavVec3& next = m_verts[(i + 1) % m_verts.size()];
		wgpDebugRendererAddLine(current.toArray(), next.toArray(), color);
	}
}

void NavPolygon::setAreaID(unsigned int newID) const {
	if (newID > 255u)
		std::cout << "NavArea Area ID %u exceeds maximum value of %u" << std::endl;
	m_areaID = (unsigned char)newID;
}

unsigned NavPolygon::getAreaID() const {
	return (unsigned)m_areaID;
}

const bool NavPolygon::isEnabled() const {
	return m_isEnabled;
}

const NavBounds& NavPolygon::getBoundingBox() const {
	return m_boundingBox;
}

const std::vector<NavVec3>& NavPolygon::getVerts() const {
	return m_verts;
}

void NavPolygon::setVerts(const std::vector<NavVec3>& verts) {
	m_verts = verts;
	createBoundingBox();
}

void NavPolygon::addVert(const NavVec3& vert) {
	m_verts.push_back(vert);
	m_boundingBox.merge(vert);
}

void NavPolygon::clearVerts() {
	m_verts.clear();
	m_boundingBox.clear();
}

//Neccessary for faster NavMesh build
void NavPolygon::createBoundingBox() {
	m_boundingBox.clear();
	for (const auto& vert : m_verts) {
		m_boundingBox.merge(vert);
	}
}

void NavPolygon::setMinY(float minY) {
	m_minY = minY;
}
void NavPolygon::setMaxY(float maxY) {
	m_maxY = maxY;
}
