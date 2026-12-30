#pragma once

#include "NavTypes.h"

class OffMeshConnection {

public:
	OffMeshConnection();
	OffMeshConnection(const NavVec3& startPos, const NavVec3& endPos, float radius = 1.0f, bool bidirectional = true, unsigned char areaID = 0, unsigned short mask = 1);
	~OffMeshConnection();

	void OnRenderDebug();

	const NavVec3& getStartPosition() const;
	void setStartPosition(const NavVec3& position);

	const NavVec3& getEndPosition() const;
	void setEndPosition(const NavVec3& position);

	float getRadius() const;
	void setRadius(float radius);

	bool isBidirectional() const;
	void setBidirectional(bool bidirectional);

	unsigned short getMask() const;
	void setMask(unsigned short newMask);

	unsigned char getAreaID() const;
	void setAreaID(unsigned char newAreaID);

private:

	NavVec3 m_startPosition;
	NavVec3 m_endPosition;
	float m_radius;
	bool m_bidirectional;
	unsigned char m_areaID;
	unsigned short m_mask;
};