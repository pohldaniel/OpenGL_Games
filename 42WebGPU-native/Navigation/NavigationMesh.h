#pragma once

#include <memory>
#include <vector>
#include <unordered_set>

#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <Recast.h>

#include "NavTypes.h"
#include "Navigable.h"
#include "NavBuildData.h"
#include "OffMeshConnection.h"
#include "NavArea.h"
#include "NavPolygon.h"

enum NavmeshPartitionType {
	NAVMESH_PARTITION_WATERSHED = 0,
	NAVMESH_PARTITION_MONOTONE
};

struct FindPathData {
	dtPolyRef pathPolys[2048];
	float pathPoints[2048 * 3];
	unsigned char pathFlags[2048];
	dtPolyRef smoothPolys[2048];
};

struct NavigationPathPoint {
	enum NavmeshPathPointFlag {
		NONE = 0,
		START = 1,
		END = 2,
		OFF_MESH = 4
	};

	NavVec3 position;
	NavmeshPathPointFlag flag;
	unsigned char areaID;
};

struct NavGeometryInfo {
	unsigned int lodLevel = 0;
	NavMat4 transform;
	NavBounds boundingBox;
	NavMeshSource source;
};

class NavigationMesh {

	friend class CrowdManager;

public:
	NavigationMesh();
	virtual ~NavigationMesh();

	void OnRenderDebug();

	virtual bool allocate(const NavBounds& boundingBox, unsigned int maxTiles);
	virtual bool build();
	virtual bool build(const NavBounds& boundingBox);
	virtual bool build(const std::array<int, 2>& from, const std::array<int, 2>& to);

	virtual std::vector<unsigned char> getTileData(const std::array<int, 2>& tile) const;
	virtual bool addTile(const std::vector<unsigned char>& tileData);
	virtual bool removeTile(const std::array<int, 2>& tile);
	virtual void removeAllTiles();

	bool hasTile(const std::array<int, 2>& tile) const;
	NavBounds getTileBoundingBox(const std::array<int, 2>& tile) const;
	std::array<int, 2> getTileIndex(const NavVec3& position) const;

	NavVec3 findNearestPoint(const NavVec3& point, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), const dtQueryFilter* filter = nullptr, dtPolyRef* nearestRef = nullptr);
	NavVec3 moveAlongSurface(const NavVec3& start, const NavVec3& end, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), int maxVisited = 3, const dtQueryFilter* filter = nullptr);

	void findPath(std::vector<NavVec3>& dest, const NavVec3& start, const NavVec3& end, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), const dtQueryFilter* filter = nullptr);
	void findPath(std::vector<NavigationPathPoint>& dest, const NavVec3& start, const NavVec3& end, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), const dtQueryFilter* filter = nullptr);

	NavVec3 getRandomPoint(const dtQueryFilter* filter = nullptr, dtPolyRef* randomRef = nullptr);
	NavVec3 getRandomPointInCircle(const NavVec3& center, float radius, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), const dtQueryFilter* filter = nullptr, dtPolyRef* randomRef = nullptr);

	float getDistanceToWall(const NavVec3& point, float radius, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), const dtQueryFilter* filter = nullptr, NavVec3* hitPos = nullptr, NavVec3* hitNormal = nullptr);
	NavVec3 raycast(const NavVec3& start, const NavVec3& end, const NavVec3& extents = NavVec3(1.0f, 1.0f, 1.0f), const dtQueryFilter* filter = nullptr, NavVec3* hitNormal = nullptr);

	void setTileSize(int size);
	void setCellSize(float size);
	void setCellHeight(float height);
	void setAgentHeight(float height);
	void setAgentRadius(float radius);
	void setAgentMaxClimb(float maxClimb);
	void setAgentMaxSlope(float maxSlope);
	void setRegionMinSize(float size);
	void setRegionMergeSize(float size);
	void setEdgeMaxLength(float length);
	void setEdgeMaxError(float error);
	void setDetailSampleDistance(float distance);
	void setDetailSampleMaxError(float error);
	void setPadding(const NavVec3& padding);
	void setAreaCost(unsigned int areaID, float cost);
	void setPartitionType(NavmeshPartitionType partitionType);
	void setDrawOffMeshConnections(bool enable);
	void setDrawNavAreas(bool enable);
	void setDrawNavPolygons(bool enable);

	int getTileSize() const { return m_tileSize; }
	float getCellSize() const { return m_cellSize; }
	float getCellHeight() const { return m_cellHeight; }
	float getAgentHeight() const { return m_agentHeight; }
	float getAgentRadius() const { return m_agentRadius; }
	float getAgentMaxClimb() const { return m_agentMaxClimb; }
	float getAgentMaxSlope() const { return m_agentMaxSlope; }
	float getRegionMinSize() const { return m_regionMinSize; }
	float getRegionMergeSize() const { return m_regionMergeSize; }
	float getEdgeMaxLength() const { return m_edgeMaxLength; }
	float getEdgeMaxError() const { return m_edgeMaxError; }
	float getDetailSampleDistance() const { return m_detailSampleDistance; }
	float getDetailSampleMaxError() const { return m_detailSampleMaxError; }
	const NavVec3& getPadding() const { return m_padding; }
	float getAreaCost(unsigned int areaID) const;

	bool isInitialized() const { return m_navMesh != nullptr; }
	const NavBounds& getBoundingBox() const { return m_boundingBox; }
	NavBounds getWorldBoundingBox() const;
	std::array<int, 2> getNumTiles() const { return { (int)m_numTilesX, (int)m_numTilesZ }; }
	NavmeshPartitionType getPartitionType() { return m_partitionType; }
	bool getDrawOffMeshConnections() const { return m_drawOffMeshConnections; }
	bool getDrawNavAreas() const { return m_drawNavAreas; }
	bool getDrawNavPolygons() const { return m_drawNavPolygons; }

	void addNavigable(const Navigable& navigable);
	void clearNavigables();

	void addOffMeshConnection(const OffMeshConnection& connection);
	void clearOffMeshConnections();

	void addNavArea(const NavArea& area);
	void clearNavAreas();

	void addNavPolygon(const NavPolygon& polygon);
	void clearNavPolygons();

protected:
	virtual bool buildTile(std::vector<NavGeometryInfo>& geometryList, int x, int z);
	virtual unsigned int buildTiles(std::vector<NavGeometryInfo>& geometryList, const std::array<int, 2>& from, const std::array<int, 2>& to);
	virtual bool writeTile(std::vector<unsigned char>& dest, int x, int z) const;
	virtual bool readTile(const std::vector<unsigned char>& data, bool silent);

	bool initializeQuery();
	virtual void releaseNavigationMesh();

	void addTriMeshGeometry(NavBuildData* build, const NavMeshSource& source, unsigned int& vertexCount);

	dtNavMesh* m_navMesh;
	dtNavMeshQuery* m_navMeshQuery;
	dtQueryFilter* m_queryFilter;
	FindPathData* m_pathData;

	int m_tileSize;
	float m_cellSize;
	float m_cellHeight;
	float m_agentHeight;
	float m_agentRadius;
	float m_agentMaxClimb;
	float m_agentMaxSlope;
	float m_regionMinSize;
	float m_regionMergeSize;
	float m_edgeMaxLength;
	float m_edgeMaxError;
	float m_detailSampleDistance;
	float m_detailSampleMaxError;
	NavVec3 m_padding;

	unsigned int m_numTilesX;
	unsigned int m_numTilesZ;
	NavBounds m_boundingBox;
	NavmeshPartitionType m_partitionType;
	bool m_keepInterResults;
	bool m_internalEdgeRemove;

	bool m_drawOffMeshConnections;
	bool m_drawNavAreas;
	bool m_drawNavPolygons;

	std::vector<Navigable> m_navigables;
	std::vector<OffMeshConnection> m_offMeshConnections;
	std::vector<NavArea> m_navAreas;
	std::vector<NavPolygon> m_navPolygons;
};