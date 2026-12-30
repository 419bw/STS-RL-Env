#pragma once

#include "src/core/RandomManager.h"
#include "src/map/MapRenderer.h"

struct MapGeneratorParams {
    int height = 15;
    int width = 7;
    int pathDensity = 6;
    int minAncestorGap = 3;
    int maxAncestorGap = 5;
    float eliteChanceMult = 1.0f;
};

class MapGenerator {
public:
    explicit MapGenerator(const MapGeneratorParams& params = MapGeneratorParams{});

    MapData generate(RngEngine& rng) const;

private:
    void buildTopology(MapData& map, RngEngine& rng) const;
    void assignRoomTypes(MapData& map, RngEngine& rng) const;
    int countValidNodes(const MapData& map) const;
    void fillRoomList(std::vector<NodeType>& roomList, int totalNodes, int unassignedNodes, RngEngine& rng) const;
    NodeType getNodeType(int y) const;
    void applyFixedFloors(MapData& map) const;
    std::vector<MapNode*> findParents(const MapData& map, const MapNode& node) const;
    std::vector<MapNode*> findSiblings(const MapData& map, const MapNode& node) const;
    bool ruleAssignableToRow(const MapNode& node, NodeType room) const;
    bool ruleParentMatches(const MapData& map, const MapNode& node, NodeType room) const;
    bool ruleSiblingMatches(const MapData& map, const MapNode& node, NodeType room) const;
    NodeType getNextRoomTypeAccordingToRules(const MapData& map, MapNode& node, std::vector<NodeType>& roomList) const;

    MapGeneratorParams params_;
};
