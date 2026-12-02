#pragma once

#include "particle_system.hpp"
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>



static constexpr int    DENSE_THRESHOLD     = 8;
static constexpr int    FINE_DIM            = 2;     // 2x2 sub-cells
static constexpr int    FINE_PER_CELL       = FINE_DIM * FINE_DIM;
static constexpr double RATIO_THRESHOLD = 4.0;  // max_rad / min_rad

struct grid{
    double cell_size;         // 
    double fine_cell_size;    // cell_size / FINE_DIM
    int num_rows;
    int num_cols;
    int num_cells;

   
    std::vector<std::vector<int>> bucket;
    std::vector<std::array<int,4>> neighbors;

    //for hierarchical level
    std::vector<std::vector<int>> fine_bucket;
    std::vector<unsigned char>    fine_dense;

    
    bool hierarchical = false;

    grid(double cell_size, float width, float height)
        : cell_size(cell_size),
          fine_cell_size(cell_size / FINE_DIM),
          num_rows((int)std::ceil(height / cell_size)),
          num_cols((int)std::ceil(width  / cell_size)),
          num_cells(num_rows * num_cols)
    {
        resize();
        build_neighbors();
    }

    void clear() {
        for (auto &b : bucket) b.clear();
        for (auto &b : fine_bucket) b.clear();
        std::fill(fine_dense.begin(), fine_dense.end(), 0);
        hierarchical = false;
    }

    void resize(){
        bucket.assign(num_cells, {});
        neighbors.assign(num_cells, {-1, -1, -1, -1});
        fine_bucket.assign((size_t)num_cells * FINE_PER_CELL, {});
        fine_dense.assign(num_cells, 0);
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

    int fine_subcell_of(int coarse_cell, float x, float y) const {
        int col = coarse_cell % num_cols;
        int row = coarse_cell / num_cols;
        double ox = col * cell_size;
        double oy = row * cell_size;
        int fx = std::clamp((int)std::floor((x - ox) / fine_cell_size), 0, FINE_DIM - 1);
        int fy = std::clamp((int)std::floor((y - oy) / fine_cell_size), 0, FINE_DIM - 1);
        return fy * FINE_DIM + fx;
    }

    


    void build(float size_ratio, particle_system_2D &system) {
        clear();

        int n = system.get_size();

        // Insert everything into the coarse level.
        for (int i = 0; i < n; ++i) {
            int c = cell_of(system.pos_list[i].x, system.pos_list[i].y);
            bucket[c].push_back(i);
        }

        // Decide whether the hierarchy is worth building.
        hierarchical = (size_ratio >= RATIO_THRESHOLD);
        if (!hierarchical) return;

        // Mark dense coarse cells and build their fine sub-grids.
        for (int c = 0; c < num_cells; ++c) {
            if ((int)bucket[c].size() <= DENSE_THRESHOLD) continue;
            fine_dense[c] = 1;
            for (int i : bucket[c]) {
                int k = fine_subcell_of(c, system.pos_list[i].x, system.pos_list[i].y);
                fine_bucket[(size_t)c * FINE_PER_CELL + k].push_back(i);
            }
        }
    }

    void build_neighbors() {
        for (int c = 0; c < num_cells; ++c) {
            int row = c / num_cols, col = c % num_cols;
            int n = 0;
            if (col + 1 < num_cols) neighbors[c][n++] = c + 1;
            if (row + 1 < num_rows) {
                int below = c + num_cols;
                if (col - 1 >= 0) neighbors[c][n++] = below - 1;
                neighbors[c][n++] = below;
                if (col + 1 < num_cols) neighbors[c][n++] = below + 1;
            }
        }
    }
};


inline void collision_to_particle(particle_system_2D &system, const grid &Grid) {
    for (int c = 0; c < Grid.num_cells; ++c) {
        const std::vector<int> &B = Grid.bucket[c];
        if (B.empty()) continue;

        if (Grid.hierarchical && Grid.fine_dense[c]) {
            // ----- Dense coarse cell: use fine sub-grid --------------------
            const size_t base = (size_t)c * FINE_PER_CELL;

            for (int fy = 0; fy < FINE_DIM; ++fy) {
                for (int fx = 0; fx < FINE_DIM; ++fx) {
                    const std::vector<int> &F =
                        Grid.fine_bucket[base + fy * FINE_DIM + fx];

                    for (size_t a = 0; a < F.size(); ++a)
                        for (size_t b = a + 1; b < F.size(); ++b)
                            resolve_pair(system, F[a], F[b]);

                    if (fx + 1 < FINE_DIM) {
                        const std::vector<int> &FR =
                            Grid.fine_bucket[base + fy * FINE_DIM + (fx + 1)];
                        for (int i : F) for (int j : FR) resolve_pair(system, i, j);
                    }
                    if (fy + 1 < FINE_DIM) {
                        const std::vector<int> &FB =
                            Grid.fine_bucket[base + (fy + 1) * FINE_DIM + fx];
                        for (int i : F) for (int j : FB) resolve_pair(system, i, j);
                    }
                    if (fy + 1 < FINE_DIM && fx + 1 < FINE_DIM) {
                        const std::vector<int> &FBR =
                            Grid.fine_bucket[base + (fy + 1) * FINE_DIM + (fx + 1)];
                        for (int i : F) for (int j : FBR) resolve_pair(system, i, j);
                    }
                }
            }
        } else {
            // ----- Flat mode (or sparse cell): brute force ----------------
            for (size_t a = 0; a < B.size(); ++a)
                for (size_t b = a + 1; b < B.size(); ++b)
                    resolve_pair(system, B[a], B[b]);
        }

        // ----- Cross-coarse-cell pairs (always via coarse buckets) --------
        for (int q = 0; q < 4; ++q) {
            int nc = Grid.neighbors[c][q];
            if (nc == -1) continue;
            const std::vector<int> &N = Grid.bucket[nc];
            for (int i : B) for (int j : N) resolve_pair(system, i, j);
        }
    }
}