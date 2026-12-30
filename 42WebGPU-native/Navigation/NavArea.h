#pragma once

#include "NavTypes.h"

class NavArea{

	friend class NavigationMesh;
	friend class DynamicNavigationMesh;
	 
public:

	NavArea();
	NavArea(const NavBounds& boudingBox);
	NavArea(NavArea const& rhs);
	NavArea(NavArea&& rhs) noexcept;
	NavArea& operator=(const NavArea& rhs);
	NavArea& operator=(NavArea&& rhs) noexcept;
	virtual ~NavArea();

	void OnRenderDebug() const;

	unsigned getAreaID() const;
	void setAreaID(unsigned int newID) const;
	void setBoundingBox(const NavBounds& bnds) const;
	const NavBounds& getBoundingBox() const;
	const bool isEnabled() const;

private:

	mutable NavBounds m_boundingBox;
	mutable unsigned char m_areaID;
	bool m_isEnabled;
};