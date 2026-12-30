#include <Server/SpatialHash.hh>

#include <Shared/Simulation.hh>
#include <Shared/Entity.hh>

#include <algorithm>
#include <unordered_set>

SpatialHash::SpatialHash(Simulation *sim) : simulation(sim), width(1), height(1),
    first_x(ENTITY_CAP, 0), first_y(ENTITY_CAP, 0), mark(ENTITY_CAP, 0) {}

void SpatialHash::refresh(uint32_t _width, uint32_t _height) {
    DEBUG_ONLY(assert(_width <= ARENA_WIDTH && _height <= ARENA_HEIGHT));
    width = div_round_up(_width, GRID_SIZE);
    height = div_round_up(_height, GRID_SIZE);
    // only the cells that were used have anything to clear
    for (uint32_t w = 0; w < div_round_up(GRID_CELLS, 64); ++w) {
        uint64_t bits = used[w];
        used[w] = 0;
        while (bits != 0) {
            uint32_t const cell = (w << 6) + __builtin_ctzll(bits);
            bits &= bits - 1;
            cells[cell / MAX_GRID_Y][cell % MAX_GRID_Y].clear();
        }
    }
}

void SpatialHash::insert(Entity const &ent) {
    DEBUG_ONLY(assert(ent.has_component(kPhysics));)
    uint32_t sx = fclamp(ent.get_x() - ent.get_radius(), 0, ARENA_WIDTH - 1) / GRID_SIZE;
    uint32_t sy = fclamp(ent.get_y() - ent.get_radius(), 0, ARENA_HEIGHT - 1) / GRID_SIZE;
    uint32_t ex = fclamp(ent.get_x() + ent.get_radius(), 0, ARENA_WIDTH - 1) / GRID_SIZE;
    uint32_t ey = fclamp(ent.get_y() + ent.get_radius(), 0, ARENA_HEIGHT - 1) / GRID_SIZE;
    first_x[ent.id.id] = sx;
    first_y[ent.id.id] = sy;
    for (uint32_t x = sx; x <= ex; ++x) {
        for (uint32_t y = sy; y <= ey; ++y) {
            cells[x][y].push_back(ent.id);
            uint32_t const cell = x * MAX_GRID_Y + y;
            used[cell >> 6] |= 1ull << (cell & 63);
        }
    }
}

// Goes through the cells with something in them, lowest x first and then lowest y, and through
// the pairs of each in the order they were put in. A pair is reported in the first cell the two
// have in common (a pair that shares several cells is reported once): that is the cell with the
// larger of the two first x and the larger of the two first y (see first_x), so only there.
void SpatialHash::collide(std::function<void(Simulation *, Entity &, Entity &)> on_collide) {
    uint32_t next = 0;
    while (next < GRID_CELLS) {
        // (the bits are read again for each cell: a collision can put an entity in a later cell)
        uint32_t const w = next >> 6;
        uint64_t const bits = used[w] & (~0ull << (next & 63));
        if (bits == 0) {
            next = (w + 1) << 6;
            continue;
        }
        uint32_t const index = (w << 6) + __builtin_ctzll(bits);
        next = index + 1;
        uint32_t const x = index / MAX_GRID_Y;
        uint32_t const y = index % MAX_GRID_Y;
        std::vector<EntityID> const &cell = cells[x][y];
        for (uint32_t i = 0; i < cell.size(); ++i) {
            for (uint32_t j = i + 1; j < cell.size(); ++j) {
                EntityID const a = cell[i];
                EntityID const b = cell[j];
                if (std::max(first_x[a.id], first_x[b.id]) != x) continue;
                if (std::max(first_y[a.id], first_y[b.id]) != y) continue;
                on_collide(simulation, simulation->get_ent(a), simulation->get_ent(b));
            }
        }
    }
}

void SpatialHash::query(float x, float y, float w, float h, std::function<void(Simulation *, Entity &)> cb) {
    uint32_t sx = fclamp(x - w, 0, ARENA_WIDTH - 1) / GRID_SIZE;
    uint32_t sy = fclamp(y - h, 0, ARENA_HEIGHT - 1) / GRID_SIZE;
    uint32_t ex = fclamp(x + w, 0, ARENA_WIDTH - 1) / GRID_SIZE;
    uint32_t ey = fclamp(y + h, 0, ARENA_HEIGHT - 1) / GRID_SIZE;
    if (query_depth > 0) {
        // asked from inside the callback of another query, which is using the marks
        std::unordered_set<EntityID::id_type> seen_entities;
        for (uint32_t _x = sx; _x <= ex; ++_x) {
            for (uint32_t _y = sy; _y <= ey; ++_y) {
                std::vector<EntityID> const &cell = cells[_x][_y];
                for (uint32_t i = 0; i < cell.size(); ++i) {
                    Entity &ent = simulation->get_ent(cell[i]);
                    if (ent.get_x() + ent.get_radius() < x - w) continue;
                    if (ent.get_x() - ent.get_radius() > x + w) continue;
                    if (ent.get_y() + ent.get_radius() < y - h) continue;
                    if (ent.get_y() - ent.get_radius() > y + h) continue;
                    if (seen_entities.contains(cell[i].id)) continue;
                    cb(simulation, ent);
                    seen_entities.insert(cell[i].id);
                }
            }
        }
        return;
    }
    if (++query_count == 0) {
        std::fill(mark.begin(), mark.end(), 0);
        query_count = 1;
    }
    uint32_t const serial = query_count;
    ++query_depth;
    for (uint32_t _x = sx; _x <= ex; ++_x) {
        for (uint32_t _y = sy; _y <= ey; ++_y) {
            uint32_t const index = _x * MAX_GRID_Y + _y;
            if (!((used[index >> 6] >> (index & 63)) & 1)) continue;
            std::vector<EntityID> const &cell = cells[_x][_y];
            for (uint32_t i = 0; i < cell.size(); ++i) {
                Entity &ent = simulation->get_ent(cell[i]);
                if (ent.get_x() + ent.get_radius() < x - w) continue;
                if (ent.get_x() - ent.get_radius() > x + w) continue;
                if (ent.get_y() + ent.get_radius() < y - h) continue;
                if (ent.get_y() - ent.get_radius() > y + h) continue;
                if (mark[cell[i].id] == serial) continue;
                cb(simulation, ent);
                mark[cell[i].id] = serial;
            }
        }
    }
    --query_depth;
}
