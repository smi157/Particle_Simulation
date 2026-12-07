#include <raylib.h>
#include <raymath.h>
#include <cmath>
#include "include/particle_system.hpp"
#include "include/grid.hpp"
#include "include/snapshot_system.hpp"

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>





int main() {
    InitWindow(1280, 720, "Particle_Physics_3D");

    int monitor = GetCurrentMonitor();
    float screen_w = (float)GetMonitorWidth(monitor);
    float screen_h = (float)GetMonitorHeight(monitor);

    SetTargetFPS(60);
    SetWindowSize((int)screen_w, (int)screen_h);
    ToggleFullscreen();

    // 3D simulation box dimensions (in meters)
    const float box_w = 10.0f;
    const float box_h = 10.0f;
    const float box_d = 10.0f;

    // 3D Camera orbiting the center of the box
    Vector3 box_center = { box_w * 0.5f, box_h * 0.5f, box_d * 0.5f };
    float cam_yaw   = 0.6f;
    float cam_pitch = 0.35f;
    float cam_dist  = 18.0f;

    Camera3D camera = { 0 };
    camera.target     = box_center;
    camera.up         = { 0.0f, 1.0f, 0.0f };
    camera.fovy       = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    bool paused = false;
    static const float paused_delta_time = 1.0f / 60.0f;
    bool show_config = false;

    bool is_3d = true;

    particle_system_3D test;
    const int   substeps = 4;
    const float vel_damp = 0.999f;

    // Defaults in meters, kg, m/s, m/s^2 (+Y is UP in 3D)
    float curr_rad    = 0.20f;
    float curr_mass   = 10.0f;
    float curr_vel_x  = 0.0f;
    float curr_vel_y  = 0.0f;
    float curr_vel_z  = 0.0f;
    float curr_acc_x  = 0.0f;
    float curr_acc_y  = -9.8f;
    float curr_acc_z  = 0.0f;
    float curr_charge = 0.0f;

    // min_cell_size = 0.5m -> 20x20x20 = 8,000 cells at level 0
    grid Grid{ 0.5, box_w, box_h, is_3d ? box_d : 0.0f };

    Rectangle slider_rad    = { 200, 130, 350, 28 };
    Rectangle slider_mass   = { 200, 170, 350, 28 };
    Rectangle slider_vel_x  = { 200, 210, 350, 28 };
    Rectangle slider_vel_y  = { 200, 250, 350, 28 };
    Rectangle slider_vel_z  = { 200, 290, 350, 28 };
    Rectangle slider_acc_x  = { 200, 330, 350, 28 };
    Rectangle slider_acc_y  = { 200, 370, 350, 28 };
    Rectangle slider_acc_z  = { 200, 410, 350, 28 };
    Rectangle slider_charge = { 200, 450, 350, 28 };
    Rectangle config_box    = { screen_w - 220, 40, 180, 35 };

    std::vector<snapshot> history;
    int current_frame = 0;

    while (!WindowShouldClose()) {
        float delta_time = std::min(GetFrameTime(), 1.0f / 30.0f);
        float substep_dt = delta_time / substeps;
        Vector2 mousePos = GetMousePosition();

        // Orbit camera with Right-Click drag + Mouse Wheel zoom
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            Vector2 md = GetMouseDelta();
            cam_yaw   -= md.x * 0.005f;
            cam_pitch  = std::clamp(cam_pitch + md.y * 0.005f, -1.4f, 1.4f);
        }
        cam_dist = std::clamp(cam_dist - GetMouseWheelMove() * 1.2f, 4.0f, 50.0f);

        camera.position = {
            box_center.x + cam_dist * std::cos(cam_pitch) * std::sin(cam_yaw),
            box_center.y + cam_dist * std::sin(cam_pitch),
            box_center.z + cam_dist * std::cos(cam_pitch) * std::cos(cam_yaw)
        };

        // Pause toggle
        if (IsKeyPressed(KEY_SPACE)) {
            paused = !paused;
            history.clear();
            current_frame = 0;
            if (paused) {
                history.push_back(capture(test));
            }
        }

        // Left-click spawns a particle by intersecting mouse ray with plane z = box_d / 2
        if (!CheckCollisionPointRec(mousePos, config_box) && !show_config) {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                Ray ray = GetScreenToWorldRay(mousePos, camera);
                if (std::fabs(ray.direction.z) > 1e-6f) {
                    float t = (box_center.z - ray.position.z) / ray.direction.z;
                    if (t > 0.0f) {
                        Vector3 hit = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
                        hit.x = std::clamp(hit.x, curr_rad, box_w - curr_rad);
                        hit.y = std::clamp(hit.y, curr_rad, box_h - curr_rad);
                        hit.z = std::clamp(hit.z, curr_rad, box_d - curr_rad);

                        float vz = is_3d ? curr_vel_z : 0.0f;
                        float az = is_3d ? curr_acc_z : 0.0f;

                        test.add_particle(
                            hit,
                            { curr_vel_x, curr_vel_y, curr_vel_z },
                            { curr_acc_x, curr_acc_y, curr_acc_z },
                            curr_rad, curr_mass, curr_charge
                        );

                        if (paused) {
                            history.clear();
                            history.push_back(capture(test));
                            current_frame = 0;
                        }
                    }
                }
            }
        }

        
        if (!paused) {
            for (int s = 0; s < substeps; ++s) {
                update_pos(test, substep_dt, vel_damp);
                Grid.build(test);

                for (int iter = 0; iter < 4; ++iter) {
                    collision_to_particle(test, Grid);
                    collision_to_wall(test, box_w, box_h, box_d);
                }
            }
        }
        
        else {
            if (IsKeyPressed(KEY_RIGHT)) {
                if (current_frame + 1 < (int)history.size()) {
                    current_frame++;
                    restore(test, history[current_frame]);
                } else {
                    paused_simulation(test, Grid, paused_delta_time, substeps, vel_damp, box_w, box_h, box_d);
                    history.push_back(capture(test));
                    current_frame++;
                }
            }
            if (IsKeyPressed(KEY_LEFT) && current_frame > 0) {
                current_frame--;
                restore(test, history[current_frame]);
            }
        }

        if (IsKeyPressed(KEY_TAB)) {
            is_3d = !is_3d;

            // Optional: when switching 3D -> 2D, flatten existing particles onto the center Z plane
            if (!is_3d) {
                for (int i = 0; i < test.get_size(); ++i) {
                    test.pos_list[i].z      = box_center.z;
                    test.prev_pos_list[i].z = box_center.z;
                    test.vel_list[i].z      = 0.0f;
                    test.acc_list[i].z      = 0.0f;
                }
            }
        }

        if (is_3d) {
            camera.projection = CAMERA_PERSPECTIVE;
            camera.fovy       = 45.0f;

            if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
                Vector2 md = GetMouseDelta();
                cam_yaw   -= md.x * 0.005f;
                cam_pitch  = std::clamp(cam_pitch + md.y * 0.005f, -1.4f, 1.4f);
            }
            cam_dist = std::clamp(cam_dist - GetMouseWheelMove() * 1.2f, 4.0f, 50.0f);

            camera.position = {
                box_center.x + cam_dist * std::cos(cam_pitch) * std::sin(cam_yaw),
                box_center.y + cam_dist * std::sin(cam_pitch),
                box_center.z + cam_dist * std::cos(cam_pitch) * std::cos(cam_yaw)
            };
        } else {
            camera.projection = CAMERA_ORTHOGRAPHIC;
            camera.fovy       = box_h * 1.15f; // vertical height visible in meters
            camera.position   = { box_center.x, box_center.y, box_d + 10.0f };
            camera.target     = box_center;
        }


        BeginDrawing();
            ClearBackground(BLACK);

            BeginMode3D(camera);
                DrawCubeWires(box_center, box_w, box_h, box_d, DARKGRAY);
                DrawGrid(10, 1.0f); // 1m floor grid for depth perception

                if (!paused) {
                    draw(test);
                } else {
                    draw_ghosts(current_frame, test, history);
                }
            EndMode3D();

            // 2D HUD & Config UI
            DrawFPS(10, 10);
            DrawText(TextFormat("Particles: %d", test.get_size()), 10, 40, 24, YELLOW);
            DrawText("Left-Click: Spawn | Right-Drag: Orbit | Scroll: Zoom | Space: Pause", 10, (int)screen_h - 35, 20, LIGHTGRAY);

            if (GuiButton(config_box, "Config")) {
                show_config = !show_config;
            }

            if (show_config) {
                DrawText("Cannot Spawn Particles While In Config", 200, 80, 28, YELLOW);
                GuiSlider(slider_rad,    "Radius (m)",   TextFormat("%.2f", curr_rad),    &curr_rad,     0.1f,   1.5f);
                GuiSlider(slider_mass,   "Mass (kg)",    TextFormat("%.2f", curr_mass),   &curr_mass,    0.1f, 200.0f);
                GuiSlider(slider_vel_x,  "Vel X (m/s)",  TextFormat("%.2f", curr_vel_x),  &curr_vel_x, -20.0f,  20.0f);
                GuiSlider(slider_vel_y,  "Vel Y (m/s)",  TextFormat("%.2f", curr_vel_y),  &curr_vel_y, -20.0f,  20.0f);
                GuiSlider(slider_vel_z,  "Vel Z (m/s)",  TextFormat("%.2f", curr_vel_z),  &curr_vel_z, -20.0f,  20.0f);
                GuiSlider(slider_acc_x,  "Acc X (m/s2)", TextFormat("%.2f", curr_acc_x),  &curr_acc_x, -20.0f,  20.0f);
                GuiSlider(slider_acc_y,  "Acc Y (m/s2)", TextFormat("%.2f", curr_acc_y),  &curr_acc_y, -20.0f,  20.0f);
                GuiSlider(slider_acc_z,  "Acc Z (m/s2)", TextFormat("%.2f", curr_acc_z),  &curr_acc_z, -20.0f,  20.0f);
                GuiSlider(slider_charge, "Charge",       TextFormat("%.2f", curr_charge), &curr_charge,  0.0f, 200.0f);
            }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}