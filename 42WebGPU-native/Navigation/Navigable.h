#pragma once

#include <vector>
#include "NavTypes.h"

class Navigable {

public:
	Navigable();
	Navigable(const NavMeshSource& source);
	~Navigable();

	void addSource(const NavMeshSource& source);
	void clearSources();

	const std::vector<NavMeshSource>& getSources() const;
	std::vector<NavMeshSource>& getSources();

	NavBounds getWorldBoundingBox() const;

	bool isEnabled() const;
	void setEnabled(bool enabled);

private:
	std::vector<NavMeshSource> m_sources;
	bool m_enabled;
};