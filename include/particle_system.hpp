#pragma once

#include <cmath>
#include <raylib.h>
#include <raymath.h>
#include <vector>

inline const float restitution_particle_particle = 0.75f;
inline const float restitution_particle_wall     = 0.90f;

struct particle_system_3D {
    std::vector<Vector3> pos_list;
    std::vector<Vector3> prev_pos_list;
    std::vector<Vector3> vel_list;
    std::vector<Vector3> acc_list;
    std::vector<float>   rad_list;
    std::vector<float>   mass_list;
    std::vector<float>   charge_list;
    std::vector<bool>    just_added;

    void add_particle(Vector3 pos, Vector3 vel, Vector3 acc, float rad, float mass, float charge) {
        pos_list.push_back(pos);
        prev_pos_list.push_back(pos);
        vel_list.push_back(vel);
        acc_list.push_back(acc);
        rad_list.push_back(rad);
        mass_list.push_back(mass);
        charge_list.push_back(charge);
        just_added.push_back(true);
    }

    int get_size() const {
        return (int)pos_list.size();
    }
};

inline void update_pos(particle_system_3D &system, float dt, float vel_damp) {
    int size = system.get_size();

    for (int i = 0; i < size; i++) {
        if (system.just_added[i]) {
            system.prev_pos_list[i].x = system.pos_list[i].x - system.vel_list[i].x * dt;
            system.prev_pos_list[i].y = system.pos_list[i].y - system.vel_list[i].y * dt;
            system.prev_pos_list[i].z = system.pos_list[i].z - system.vel_list[i].z * dt;
            system.just_added[i] = false;
        }

        Vector3 next;
        next.x = 2.0f * system.pos_list[i].x - system.prev_pos_list[i].x + system.acc_list[i].x * dt * dt;
        next.y = 2.0f * system.pos_list[i].y - system.prev_pos_list[i].y + system.acc_list[i].y * dt * dt;
        next.z = 2.0f * system.pos_list[i].z - system.prev_pos_list[i].z + system.acc_list[i].z * dt * dt;

        system.prev_pos_list[i] = system.pos_list[i];

        system.vel_list[i].x = (next.x - system.pos_list[i].x) / dt;
        system.vel_list[i].y = (next.y - system.pos_list[i].y) / dt;
        system.vel_list[i].z = (next.z - system.pos_list[i].z) / dt;

        next.x = system.pos_list[i].x + (next.x - system.pos_list[i].x) * vel_damp;
        next.y = system.pos_list[i].y + (next.y - system.pos_list[i].y) * vel_damp;
        next.z = system.pos_list[i].z + (next.z - system.pos_list[i].z) * vel_damp;

        system.pos_list[i] = next;
    }
}

inline void draw(const particle_system_3D &system) {
    for (int i = 0; i < system.get_size(); i++) {
        DrawSphere(system.pos_list[i], system.rad_list[i], YELLOW);
    }
}

inline void collision_to_wall(particle_system_3D &system, float width, float height, float depth) {
    int size = system.get_size();

    for (int i = 0; i < size; i++) {
        float r = system.rad_list[i];

        // Right wall (X)
        if (system.pos_list[i].x + r > width) {
            float vx = system.pos_list[i].x - system.prev_pos_list[i].x;
            system.pos_list[i].x = width - r;
            if (vx > 0.0f) system.prev_pos_list[i].x = system.pos_list[i].x + vx * restitution_particle_wall;
        }
        // Left wall (X)
        if (system.pos_list[i].x - r < 0.0f) {
            float vx = system.pos_list[i].x - system.prev_pos_list[i].x;
            system.pos_list[i].x = r;
            if (vx < 0.0f) system.prev_pos_list[i].x = system.pos_list[i].x + vx * restitution_particle_wall;
        }

        // Ceiling (Y)
        if (system.pos_list[i].y + r > height) {
            float vy = system.pos_list[i].y - system.prev_pos_list[i].y;
            system.pos_list[i].y = height - r;
            if (vy > 0.0f) system.prev_pos_list[i].y = system.pos_list[i].y + vy * restitution_particle_wall;
        }
        // Floor (Y)
        if (system.pos_list[i].y - r < 0.0f) {
            float vy = system.pos_list[i].y - system.prev_pos_list[i].y;
            system.pos_list[i].y = r;
            if (vy < 0.0f) system.prev_pos_list[i].y = system.pos_list[i].y + vy * restitution_particle_wall;
        }

        // Back wall (Z)
        if (system.pos_list[i].z + r > depth) {
            float vz = system.pos_list[i].z - system.prev_pos_list[i].z;
            system.pos_list[i].z = depth - r;
            if (vz > 0.0f) system.prev_pos_list[i].z = system.pos_list[i].z + vz * restitution_particle_wall;
        }
        // Front wall (Z)
        if (system.pos_list[i].z - r < 0.0f) {
            float vz = system.pos_list[i].z - system.prev_pos_list[i].z;
            system.pos_list[i].z = r;
            if (vz < 0.0f) system.prev_pos_list[i].z = system.pos_list[i].z + vz * restitution_particle_wall;
        }
    }
}

inline void resolve_pair(particle_system_3D &system, int i, int j) {
    Vector3 d = {
        system.pos_list[j].x - system.pos_list[i].x,
        system.pos_list[j].y - system.pos_list[i].y,
        system.pos_list[j].z - system.pos_list[i].z
    };

    float r_sum = system.rad_list[i] + system.rad_list[j];
    float dist2 = d.x * d.x + d.y * d.y + d.z * d.z;

    if (dist2 >= r_sum * r_sum || dist2 < 1e-6f) return;

    float dist = std::sqrt(dist2);
    Vector3 nrm = { d.x / dist, d.y / dist, d.z / dist };
    float overlap = r_sum - dist;

    float m_i = system.mass_list[i];
    float m_j = system.mass_list[j];
    float total = m_i + m_j;

    float corr_i = overlap * (m_j / total);
    float corr_j = overlap * (m_i / total);

    // Position correction
    system.pos_list[i].x -= nrm.x * corr_i;
    system.pos_list[i].y -= nrm.y * corr_i;
    system.pos_list[i].z -= nrm.z * corr_i;
    system.pos_list[j].x += nrm.x * corr_j;
    system.pos_list[j].y += nrm.y * corr_j;
    system.pos_list[j].z += nrm.z * corr_j;

    system.prev_pos_list[i].x -= nrm.x * corr_i;
    system.prev_pos_list[i].y -= nrm.y * corr_i;
    system.prev_pos_list[i].z -= nrm.z * corr_i;
    system.prev_pos_list[j].x += nrm.x * corr_j;
    system.prev_pos_list[j].y += nrm.y * corr_j;
    system.prev_pos_list[j].z += nrm.z * corr_j;

    // Velocity impulse
    Vector3 dp_i = {
        system.pos_list[i].x - system.prev_pos_list[i].x,
        system.pos_list[i].y - system.prev_pos_list[i].y,
        system.pos_list[i].z - system.prev_pos_list[i].z
    };
    Vector3 dp_j = {
        system.pos_list[j].x - system.prev_pos_list[j].x,
        system.pos_list[j].y - system.prev_pos_list[j].y,
        system.pos_list[j].z - system.prev_pos_list[j].z
    };

    float vn = (dp_j.x - dp_i.x) * nrm.x
             + (dp_j.y - dp_i.y) * nrm.y
             + (dp_j.z - dp_i.z) * nrm.z;
    if (vn > 0.0f) return;

    // Kill bounce on tiny resting contacts so stacks stay stable
    float e = (-vn < 0.0005f) ? 0.0f : restitution_particle_particle;
    float impulse = -(1.0f + e) * vn / (1.0f / m_i + 1.0f / m_j);

    dp_i.x -= (impulse / m_i) * nrm.x;
    dp_i.y -= (impulse / m_i) * nrm.y;
    dp_i.z -= (impulse / m_i) * nrm.z;
    dp_j.x += (impulse / m_j) * nrm.x;
    dp_j.y += (impulse / m_j) * nrm.y;
    dp_j.z += (impulse / m_j) * nrm.z;

    system.prev_pos_list[i] = {
        system.pos_list[i].x - dp_i.x,
        system.pos_list[i].y - dp_i.y,
        system.pos_list[i].z - dp_i.z
    };
    system.prev_pos_list[j] = {
        system.pos_list[j].x - dp_j.x,
        system.pos_list[j].y - dp_j.y,
        system.pos_list[j].z - dp_j.z
    };
}