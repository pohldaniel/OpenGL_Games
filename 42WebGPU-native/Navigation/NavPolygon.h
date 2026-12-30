#pragma once

#include "NavTypes.h"

class NavPolygon{

	friend class NavigationMesh;
	friend class DynamicNavigationMesh;
	 
public:

	NavPolygon();
	NavPolygon(NavPolygon const& rhs);
	NavPolygon(NavPolygon&& rhs) noexcept;
	NavPolygon& operator=(const NavPolygon& rhs);
	NavPolygon& operator=(NavPolygon&& rhs) noexcept;
	virtual ~NavPolygon();

	void OnRenderDebug() const;

	unsigned getAreaID() const;
	void setAreaID(unsigned int newID) const;
	const bool isEnabled() const;
	const NavBounds& getBoundingBox() const;
	void createBoundingBox();

	void setMinY(float minY);
	void setMaxY(float maxY);
	void setVerts(float* verts);

	const std::vector<NavVec3>& getVerts() const;
	void setVerts(const std::vector<NavVec3>& verts);
	void addVert(const NavVec3& vert);
	void clearVerts();

private:
	NavBounds m_boundingBox;
	mutable unsigned char m_areaID;
	bool m_isEnabled;
	std::vector<NavVec3> m_verts;
	float m_minY;
	float m_maxY;
};