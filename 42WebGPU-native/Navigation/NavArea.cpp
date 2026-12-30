#include <iostream>
#include <array>

#include <WebGPU/WgpDebugRenderer.h>
#include "NavArea.h"

static const unsigned MAX_NAV_AREA_ID = 255;
static const NavVec3 DEFAULT_BOUNDING_BOX_MIN(-10.0f, -10.0f, -10.0f);
static const NavVec3 DEFAULT_BOUNDING_BOX_MAX(10.0f, 10.0f, 10.0f);
static const unsigned DEFAULT_AREA_ID = 0;

NavArea::NavArea() :
	m_areaID(DEFAULT_AREA_ID),
	m_boundingBox(DEFAULT_BOUNDING_BOX_MIN, DEFAULT_BOUNDING_BOX_MAX),
	m_isEnabled(true)
{

}

NavArea::NavArea(const NavBounds& boudingBox) :
	m_areaID(DEFAULT_AREA_ID),
	m_boundingBox(boudingBox),
	m_isEnabled(true){

}

NavArea::NavArea(NavArea const& rhs) : m_boundingBox(rhs.m_boundingBox), m_areaID(rhs.m_areaID), m_isEnabled(rhs.m_isEnabled) {

}

NavArea::NavArea(NavArea&& rhs) noexcept : m_boundingBox(rhs.m_boundingBox), m_areaID(rhs.m_areaID), m_isEnabled(rhs.m_isEnabled) {

}

NavArea& NavArea::operator=(const NavArea& rhs) {
	m_boundingBox = rhs.m_boundingBox;
	m_areaID = rhs.m_areaID;
	m_isEnabled = rhs.m_isEnabled;
	return *this;
}

NavArea& NavArea::operator=(NavArea&& rhs) noexcept {
	m_boundingBox = rhs.m_boundingBox;
	m_areaID = rhs.m_areaID;
	m_isEnabled = rhs.m_isEnabled;
	return *this;
}

NavArea::~NavArea(){
}

void NavArea::OnRenderDebug() const {
	if (m_isEnabled) {
		wgpDebugRendererAddCube(m_boundingBox.min.toArray(), m_boundingBox.max.toArray(), { 0.0f, 1.0f, 0.0f, 1.0f });
	}
}

void NavArea::setAreaID(unsigned int newID) const {
	if (newID > MAX_NAV_AREA_ID)
		std::cout << "NavArea Area ID %u exceeds maximum value of %u" << std::endl;
	m_areaID = (unsigned char)newID;
}

void NavArea::setBoundingBox(const NavBounds& bnds) const {
	m_boundingBox = bnds;
}

const NavBounds& NavArea::getBoundingBox() const {
	return m_boundingBox;
}

unsigned NavArea::getAreaID() const {
	return (unsigned)m_areaID;
}

const bool NavArea::isEnabled() const {
	return m_isEnabled;
}