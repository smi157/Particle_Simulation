#pragma once

#include "particle_system.hpp"
#include "grid.hpp"

const int   MAX_GHOSTS       = 8;
const float GHOST_BASE_ALPHA = 70.0f;

struct snapshot {
    std::vector<Vector3> pos;
    std::vector<Vector3> prev_pos;
    std::vector<Vector3> vel;
    std::vector<bool>    just_added;
};

inline snapshot capture(const particle_system_3D &s) {
    return { s.pos_list, s.prev_pos_list, s.vel_list, s.just_added };
}

inline void restore(particle_system_3D &s, const snapshot &snap) {
    s.pos_list      = snap.pos;
    s.prev_pos_list = snap.prev_pos;
    s.vel_list      = snap.vel;
    s.just_added    = snap.just_added;
    s.vel_list.resize(s.pos_list.size());
}

inline void paused_simulation(particle_system_3D &test, grid &Grid, float frame_dt,
                              int substeps, float vel_damp,
                              float width, float height, float depth) {
    float substep_dt = frame_dt / substeps;

    for (int s = 0; s < substeps; ++s) {
        update_pos(test, substep_dt, vel_damp);
        Grid.build(test);

        for (int iter = 0; iter < 4; ++iter) {
            collision_to_particle(test, Grid);
            collision_to_wall(test, width, height, depth);
        }
    }
}

inline void draw_snapshot(const snapshot &snap, const particle_system_3D &s, Color c) {
    for (int i = 0; i < (int)snap.pos.size(); ++i) {
        DrawSphere(snap.pos[i], s.rad_list[i], c);
    }
}

inline void draw_ghosts(int current_frame, const particle_system_3D &test, const std::vector<snapshot> &history) {
    // Past ghosts (yellow)
    int first_ghost = std::max(0, current_frame - MAX_GHOSTS);
    for (int f = first_ghost; f < current_frame; ++f) {
        int   age   = current_frame - f;
        float frac  = 1.0f - (float)age / MAX_GHOSTS;
        int   alpha = (int)(GHOST_BASE_ALPHA * frac);
        if (alpha <= 2) continue;
        draw_snapshot(history[f], test, {253, 249, 0, (unsigned char)alpha});
    }

    // Future ghosts (blue)
    int last_ghost = std::min((int)history.size() - 1, current_frame + MAX_GHOSTS);
    for (int f = current_frame + 1; f <= last_ghost; ++f) {
        int   age   = f - current_frame;
        float frac  = 1.0f - (float)age / MAX_GHOSTS;
        int   alpha = (int)(GHOST_BASE_ALPHA * frac);
        if (alpha <= 2) continue;
        draw_snapshot(history[f], test, {0, 121, 241, (unsigned char)alpha});
    }

    // Current frame (opaque)
    draw_snapshot(history[current_frame], test, YELLOW);
}