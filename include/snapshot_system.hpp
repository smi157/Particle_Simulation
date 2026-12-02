#pragma once

#include "particle_system.hpp"
#include "grid.hpp"



const int   MAX_GHOSTS       = 8;    // how many past frames to show
const float GHOST_BASE_ALPHA = 70.0f; // 0 to 255.


struct snapshot {
    std::vector<Vector2> pos;
    std::vector<Vector2> prev_pos;
    std::vector<Vector2> vel;
    std::vector<bool>    just_added;
};

inline snapshot capture(const particle_system_2D &s) {
    return { s.pos_list, s.prev_pos_list, s.vel_list, s.just_added };
}

inline void restore(particle_system_2D &s, const snapshot &snap) {
    s.pos_list      = snap.pos;
    s.prev_pos_list = snap.prev_pos;
    s.vel_list = snap.vel;
    s.just_added    = snap.just_added;
    

    s.vel_list.resize(s.pos_list.size());
}



inline void paused_simulation(particle_system_2D &test, grid &Grid, float frame_dt, int substeps, float vel_damp, float width, float height, float size_ratio) {
    float substep_dt = frame_dt / substeps; // frame_dt is redefined here, it is now "paused_delta_time". Substep value stay the same. 

    for (int s = 0; s < substeps; ++s) {
        update_pos(test, substep_dt, vel_damp);
        collision_to_wall(test, substep_dt, width, height);


        Grid.build(size_ratio, test);
        collision_to_particle(test, Grid);

        
    }
}


inline void draw_snapshot(const snapshot &snap, const particle_system_2D &s, Color c) {
    for (int i = 0; i < (int)snap.pos.size(); ++i) {
        DrawCircle(snap.pos[i].x, snap.pos[i].y, s.rad_list[i], c);
    }
}



inline void draw_ghosts(int current_frame, const particle_system_2D &test, std::vector<snapshot> history){
    // Past ghosts(Yellow)
    int first_ghost = std::max(0, current_frame - MAX_GHOSTS);
    for (int f = first_ghost; f < current_frame; ++f) {

        int   age  = current_frame - f;
        float frac = 1.0f - (float)age / MAX_GHOSTS;
        int   alpha = (int)(GHOST_BASE_ALPHA * frac);

        if (alpha <= 2) continue; // these particles are basically invisible, there is no need to draw them.

        draw_snapshot(history[f], test, {253, 249, 0, (unsigned char)alpha});
    }

    // Future ghosts(blue)
    int last_ghost = std::min((int)history.size() - 1, current_frame + MAX_GHOSTS);
    for (int f = current_frame + 1; f <= last_ghost; ++f) {

        int   age  = f - current_frame;
        float frac = 1.0f - (float)age / MAX_GHOSTS;
        int   alpha = (int)(GHOST_BASE_ALPHA * frac);

        if (alpha <= 2) continue; // same logic as the past ghosts loop.

        draw_snapshot(history[f], test, {0, 121, 241, (unsigned char)alpha});
    }

    // Current frame(opaque particle)
    draw_snapshot(history[current_frame], test, YELLOW);
}
