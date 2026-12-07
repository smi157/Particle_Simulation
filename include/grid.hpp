#pragma once

#include "particle_system.hpp"
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>

struct grid_level {
    double cell_size;
    int num_cols;   // X
    int num_rows;   // Y
    int num_depth;  // Z
    int num_cells;
    int particle_count = 0;

    std::vector<std::vector<int>> bucket;
    std::vector<std::array<int, 13>> neighbors;

    std::vector<int> active_cells;

    grid_level(double cell_size, float width, float height, float depth)
        : cell_size(cell_size),
          num_cols(std::max(1, (int)std::ceil(width  / cell_size))),
          num_rows(std::max(1, (int)std::ceil(height / cell_size))),
          num_depth(std::max(1, (int)std::ceil(depth / cell_size))),
          num_cells(num_cols * num_rows * num_depth)
    {
        bucket.assign(num_cells, {});
        neighbors.assign(num_cells, {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1});
        build_neighbors();
    }

    void clear() {
        if (particle_count == 0) return;
        for (int c : active_cells) bucket[c].clear();
        active_cells.clear();
        particle_count = 0;

    }

    int cell_index(int col, int row, int dep) const {
        col = std::clamp(col, 0, num_cols - 1);
        row = std::clamp(row, 0, num_rows - 1);
        dep = std::clamp(dep, 0, num_depth - 1);
        return (dep * num_rows + row) * num_cols + col;
    }

    int cell_of(float x, float y, float z) const {
        int col = (int)std::floor(x / cell_size);
        int row = (int)std::floor(y / cell_size);
        int dep = (int)std::floor(z / cell_size);
        return cell_index(col, row, dep);
    }

    void build_neighbors() {
        // 13 forward offsets cover half of the 26 surrounding 3D cells
        static constexpr int offsets[13][3] = {
            // Same Z slice (4)
            { 1,  0, 0},
            {-1,  1, 0}, { 0,  1, 0}, { 1,  1, 0},
            // Next Z slice (9)
            {-1, -1, 1}, { 0, -1, 1}, { 1, -1, 1},
            {-1,  0, 1}, { 0,  0, 1}, { 1,  0, 1},
            {-1,  1, 1}, { 0,  1, 1}, { 1,  1, 1}
        };

        for (int dep = 0; dep < num_depth; ++dep) {
            for (int row = 0; row < num_rows; ++row) {
                for (int col = 0; col < num_cols; ++col) {
                    int c = cell_index(col, row, dep);
                    int n = 0;

                    for (int k = 0; k < 13; ++k) {
                        int nc = col + offsets[k][0];
                        int nr = row + offsets[k][1];
                        int nd = dep + offsets[k][2];
                        if (nc >= 0 && nc < num_cols &&
                            nr >= 0 && nr < num_rows &&
                            nd >= 0 && nd < num_depth) {
                            neighbors[c][n++] = cell_index(nc, nr, nd);
                        }
                    }
                }
            }
        }
    }
};

struct grid {
    double min_cell_size;
    std::vector<grid_level> levels;

    grid(double min_cell_size, float width, float height, float depth)
        : min_cell_size(min_cell_size)
    {
        double max_dim = std::max({width, height, depth});
        double size = min_cell_size;

        while (true) {
            levels.emplace_back(size, width, height, depth);
            if (size >= max_dim) break;
            size *= 2.0;
        }
    }

    void clear() {
        for (auto &lvl : levels) lvl.clear();
    }

    int level_for_radius(float rad) const {
        double needed = 2.0 * rad;
        for (int l = 0; l < (int)levels.size(); ++l) {
            if (levels[l].cell_size >= needed) return l;
        }
        return (int)levels.size() - 1;
    }

    void build(const particle_system_3D &system) {
        clear();
        int n = system.get_size();

        for (int i = 0; i < n; ++i) {
            int l = level_for_radius(system.rad_list[i]);
            int c = levels[l].cell_of(
                system.pos_list[i].x,
                system.pos_list[i].y,
                system.pos_list[i].z
            );
            if (levels[l].bucket[c].empty()) {
                levels[l].active_cells.push_back(c);
            }
            levels[l].bucket[c].push_back(i);
            levels[l].particle_count++;
        }
    }
};

inline void collision_to_particle(particle_system_3D &system, const grid &Grid) {
    const int num_levels = (int)Grid.levels.size();

    for (int l = 0; l < num_levels; ++l) {
        const grid_level &L = Grid.levels[l];
        if (L.particle_count == 0) continue;

        for (int c : L.active_cells) {
            const std::vector<int> &B = L.bucket[c];
            if (B.empty()) continue;

            // 1. Same-cell collisions
            for (size_t a = 0; a < B.size(); ++a) {
                for (size_t b = a + 1; b < B.size(); ++b) {
                    resolve_pair(system, B[a], B[b]);
                }
            }

            // 2. Same-level half-neighbor collisions (13 cells checks)
            for (int q = 0; q < 13; ++q) {
                int nc = L.neighbors[c][q];
                if (nc == -1) continue;
                const std::vector<int> &N = L.bucket[nc];
                for (int i : B) {
                    for (int j : N) {
                        resolve_pair(system, i, j);
                    }
                }
            }

            // 3. Cross-level collisions (3x3x3 neighborhood in coarser levels)
            for (int h = l + 1; h < num_levels; ++h) {
                const grid_level &H = Grid.levels[h];
                if (H.particle_count == 0) continue;

                for (int i : B) {
                    int h_col = std::clamp((int)std::floor(system.pos_list[i].x / H.cell_size), 0, H.num_cols  - 1);
                    int h_row = std::clamp((int)std::floor(system.pos_list[i].y / H.cell_size), 0, H.num_rows  - 1);
                    int h_dep = std::clamp((int)std::floor(system.pos_list[i].z / H.cell_size), 0, H.num_depth - 1);

                    int c_min = std::max(0, h_col - 1), c_max = std::min(H.num_cols  - 1, h_col + 1);
                    int r_min = std::max(0, h_row - 1), r_max = std::min(H.num_rows  - 1, h_row + 1);
                    int d_min = std::max(0, h_dep - 1), d_max = std::min(H.num_depth - 1, h_dep + 1);

                    for (int d = d_min; d <= d_max; ++d) {
                        for (int r = r_min; r <= r_max; ++r) {
                            for (int col = c_min; col <= c_max; ++col) {
                                const std::vector<int> &HB = H.bucket[(d * H.num_rows + r) * H.num_cols + col];
                                for (int j : HB) {
                                    resolve_pair(system, i, j);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}