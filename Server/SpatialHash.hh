#pragma once

#include <Shared/Entity.hh>
#include <Shared/StaticData.hh>

#include <cstdint>
#include <functional>
#include <vector>

class Simulation;
class Entity;

static const uint32_t GRID_SIZE = 100 * 2;
static const uint32_t MAX_GRID_X = div_round_up(ARENA_WIDTH, GRID_SIZE);
static const uint32_t MAX_GRID_Y = div_round_up(ARENA_HEIGHT, GRID_SIZE);
// the cells are numbered x * MAX_GRID_Y + y, the order collide goes through them
static const uint32_t GRID_CELLS = MAX_GRID_X * MAX_GRID_Y;

class SpatialHash {
    Simulation *simulation;
    std::vector<EntityID> cells[MAX_GRID_X][MAX_GRID_Y];
    uint32_t width;
    uint32_t height;
    // ---- used by SpatialHashCanonical.cc only (the uniform grid does not look at them)
    // One bit for each cell with something in it. refresh clears only these cells, collide goes
    // through only these, and query skips the empty ones without touching them
    uint64_t used[div_round_up(GRID_CELLS, 64)] = {};
    // For each entity (by id): the first cell (lowest x, then lowest y) of the rectangle of cells
    // it was inserted in. Two entities that share cells share a rectangle of cells, and the first
    // cell of that is (the larger of the two first x, the larger of the two first y): collide
    // reports the pair there and nowhere else, which takes the place of remembering every pair
    std::vector<uint16_t> first_x;
    std::vector<uint16_t> first_y;
    // query tells about an entity once, however many of the cells it asks about hold it:
    // mark[id] == the number of the query that has told about it already
    std::vector<uint32_t> mark;
    uint32_t query_count = 0;
    // (queries inside the callback of a query are done the slow way, with a set)
    uint32_t query_depth = 0;
public:
    SpatialHash(Simulation *);
    void refresh(uint32_t, uint32_t);
    void insert(Entity const &);
    void collide(std::function<void(Simulation *, Entity &, Entity &)>);
    void query(float, float, float, float, std::function<void(Simulation *, Entity &)>);
};
