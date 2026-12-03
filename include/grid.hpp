#pragma once

#include "particle_system.hpp"
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>

struct grid_level {
    double cell_size;
    int num_rows;
    int num_cols;
    int num_cells;
    int particle_count = 0;

    std::vector<std::vector<int>> bucket;
    std::vector<std::array<int, 4>> neighbors;

    grid_level(double cell_size, float width, float height)
        : cell_size(cell_size),
          num_rows(std::max(1, (int)std::ceil(height / cell_size))),
          num_cols(std::max(1, (int)std::ceil(width  / cell_size))),
          num_cells(num_rows * num_cols)
    {
        bucket.assign(num_cells, {});
        neighbors.assign(num_cells, {-1, -1, -1, -1});
        build_neighbors();
    }

    void clear() {
        if (particle_count == 0) return;
        for (auto &b : bucket) b.clear();
        particle_count = 0;
    }

    int cell_index(int row, int col) const {
        row = std::clamp(row, 0, num_rows - 1);
        col = std::clamp(col, 0, num_cols - 1);
        return row * num_cols + col;
    }

    int cell_of(float x, float y) const {
        int col = (int)std::floor(x / cell_size);
        int row = (int)std::floor(y / cell_size);
        return cell_index(row, col);
    }

    void build_neighbors() {
        for (int c = 0; c < num_cells; ++c) {
            int row = c / num_cols;
            int col = c % num_cols;
            int n = 0;

            if (col + 1 < num_cols) neighbors[c][n++] = c + 1;
            if (row + 1 < num_rows) {
                int below = c + num_cols;
                if (col - 1 >= 0)       neighbors[c][n++] = below - 1;
                neighbors[c][n++] = below;
                if (col + 1 < num_cols) neighbors[c][n++] = below + 1;
            }
        }
    }
};

struct grid {
    double min_cell_size;
    std::vector<grid_level> levels;

    // min_cell_size = 16.0 keeps memory low even if you spawn tiny 0.1f particles
    grid(double min_cell_size, float width, float height)
        : min_cell_size(min_cell_size)
    {
        double max_dim = std::max(width, height);
        double size = min_cell_size;

        while (true) {
            levels.emplace_back(size, width, height);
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

    void build(const particle_system_2D &system) {
        clear();
        int n = system.get_size();

        for (int i = 0; i < n; ++i) {
            int l = level_for_radius(system.rad_list[i]);
            int c = levels[l].cell_of(system.pos_list[i].x, system.pos_list[i].y);
            levels[l].bucket[c].push_back(i);
            levels[l].particle_count++;
        }
    }
};

inline void collision_to_particle(particle_system_2D &system, const grid &Grid) {
    const int num_levels = (int)Grid.levels.size();

    for (int l = 0; l < num_levels; ++l) {
        const grid_level &L = Grid.levels[l];
        if (L.particle_count == 0) continue;

        for (int c = 0; c < L.num_cells; ++c) {
            const std::vector<int> &B = L.bucket[c];
            if (B.empty()) continue;

            // 1. Same-cell collisions
            for (size_t a = 0; a < B.size(); ++a) {
                for (size_t b = a + 1; b < B.size(); ++b) {
                    resolve_pair(system, B[a], B[b]);
                }
            }

            // 2. Same-level neighbor collisions
            for (int q = 0; q < 4; ++q) {
                int nc = L.neighbors[c][q];
                if (nc == -1) continue;
                const std::vector<int> &N = L.bucket[nc];
                for (int i : B) {
                    for (int j : N) {
                        resolve_pair(system, i, j);
                    }
                }
            }

            // 3. Cross-level collisions (this fine level vs all coarser levels)
            for (int h = l + 1; h < num_levels; ++h) {
                const grid_level &H = Grid.levels[h];
                if (H.particle_count == 0) continue;

                for (int i : B) {
                    int h_col = std::clamp((int)std::floor(system.pos_list[i].x / H.cell_size), 0, H.num_cols - 1);
                    int h_row = std::clamp((int)std::floor(system.pos_list[i].y / H.cell_size), 0, H.num_rows - 1);

                    int r_min = std::max(0, h_row - 1);
                    int r_max = std::min(H.num_rows - 1, h_row + 1);
                    int c_min = std::max(0, h_col - 1);
                    int c_max = std::min(H.num_cols - 1, h_col + 1);

                    for (int r = r_min; r <= r_max; ++r) {
                        for (int col = c_min; col <= c_max; ++col) {
                            const std::vector<int> &HB = H.bucket[r * H.num_cols + col];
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