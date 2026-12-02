#include <raylib.h>
#include <raymath.h>
#include "include/particle_system.hpp"
#include "include/grid.hpp"
#include "include/snapshot_system.hpp"

//#include "TFile.h"
//#include "TTree.h"

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>



//TFile *outFile = new TFile("my_simulation.root", "RECREATE");







int main(){

    InitWindow(1280, 720, "Particle_Physics");

    int monitor = GetCurrentMonitor();
    float width = GetMonitorWidth(monitor);
    float height = GetMonitorHeight(monitor);

    bool paused=false;
    static const float paused_delta_time = 1.0f / 60.0f; // for paused simulation


    bool show_config=false;




    SetTargetFPS(60);

   

    SetWindowSize(width, height);
    ToggleFullscreen();


    

    particle_system_2D test;

    const int substeps = 4;
    const float vel_damp = 0.999;


    
    float curr_rad = 20;
    float true_min_rad=20;
    float true_max_rad = curr_rad;

    float curr_mass=20;
    float curr_vel_x=500;
    float curr_vel_y=150;
    float curr_acc_x=0;
    float curr_acc_y=500; // value of the gravity constant in "particle_system" file
    float curr_charge=0;




    double cell_size = 2.0 * curr_rad;
    grid Grid{cell_size, width, height};
   
    Rectangle button_to_spawn_particle = {0, 0, width, height};

    Rectangle slider_hitbox_rad = { 200, 170, 400, 30 };
    Rectangle slider_hitbox_mass = {200, 210, 400, 30};
    Rectangle slider_vel_x = {200,250,400,30};
    Rectangle slider_vel_y = {200,290,400,30};
    Rectangle slider_acc_x = {200,330,400,30};
    Rectangle slider_acc_y = {200,370,400,30};
    Rectangle slider_charge = {200, 410,400,30};


    Rectangle config_box = {width-200,200,200,30};


    std::vector<snapshot> history; // records the frames at the moment of the pause and after the pause.
    int current_frame = 0; // frame 0 is the first frame.
    



    
    while (!WindowShouldClose()){


        float delta_time = GetFrameTime();

        float substep_dt = delta_time/substeps;

        Vector2 mousePos = GetMousePosition();


        if (IsKeyPressed(KEY_SPACE)) {
            paused = !paused;

            if (paused) {
                // if paused, the history vector saves the 
                history.clear();
                history.push_back({ capture(test) });
                current_frame = 0;
            } 
            
            else {
                //when unpaused the snapshot system will not be used.
                history.clear();
                current_frame = 0;
            }
            
           
        }
        
        if (CheckCollisionPointRec(mousePos,button_to_spawn_particle) && !CheckCollisionPointRec(mousePos,config_box) && !show_config){
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)){
                test.add_particle(mousePos,{curr_vel_x,curr_vel_y},{curr_acc_x,curr_acc_y},curr_rad,curr_mass,curr_charge);

                if (curr_rad>true_max_rad){
                    true_max_rad= curr_rad;
                }

                if (curr_rad<true_min_rad){
                    true_min_rad=curr_rad;
                }

                if (paused) {
                    history.clear();
                    history.push_back({ capture(test) });
                    current_frame = 0;
                }
            }
        }



        

        double desired_cell = 2.0 * true_max_rad;
        
        if (desired_cell != Grid.cell_size) {
            cell_size = desired_cell;
            Grid = grid(cell_size, width, height);
        }


        
        if (!paused){
            for (int s = 0; s < substeps; ++s) {
            update_pos(test, substep_dt,vel_damp);
            collision_to_wall(test, substep_dt, width, height);

            Grid.build(true_max_rad/true_min_rad,test);
            collision_to_particle(test, Grid);

            

                
            }
        }

        if (paused) {
            

            if (IsKeyPressed(KEY_RIGHT)) {
                if (current_frame + 1 < (int)history.size()) {
                    // Walk forward through existing history.
                    current_frame++;
                    restore(test, history[current_frame]);
                } 
                
                else {
                    // At the end, simulate a new frame, append, continue.
                    paused_simulation(test, Grid, paused_delta_time, substeps, vel_damp, width, height,true_max_rad/true_min_rad );
                    history.push_back(capture(test));
                    current_frame++;
                }
            }

            if (IsKeyPressed(KEY_LEFT)) {
                if (current_frame > 0) {
                    current_frame--;
                    // if we go back one frame, the restore function restores our previous data of all the particles.
                    // We can start the simulation wherever we want, the output will not change.
                    restore(test, history[current_frame]);
                }
            }

            
        }
       

        

        BeginDrawing();

            DrawFPS(0,0);
            
            ClearBackground(BLACK);

            
            if (!paused){
                draw(test);
            }

            else {
                draw_ghosts(current_frame, test, history);
            }





            if(GuiButton(config_box,"config")){
                show_config = !show_config;
            }

            if(show_config){
                DrawText("Can Not Spawn Particles When In Config",600,1000,50, YELLOW);

                GuiSlider(slider_hitbox_rad, "Radius", TextFormat("%.2f",curr_rad), &curr_rad, 0.1f, 200.0f);
                GuiSlider(slider_hitbox_mass, "Mass", TextFormat("%.2f",curr_mass), &curr_mass, 0.1f, 200.0f);
                GuiSlider(slider_vel_x, "Vel_x", TextFormat("%.2f",curr_vel_x), &curr_vel_x, 0.0f, 1000.0f);
                GuiSlider(slider_vel_y, "Vel_y", TextFormat("%.2f",curr_vel_y), &curr_vel_y, 0.0f, 1000.0f);
                GuiSlider(slider_acc_x, "Acc_x", TextFormat("%.2f",curr_acc_x), &curr_acc_x, 0.0f, 1000.0f);
                GuiSlider(slider_acc_y, "Acc_y", TextFormat("%.2f",curr_acc_y), &curr_acc_y, 0.0f, 1000.0f);
                GuiSlider(slider_charge, "Charge", TextFormat("%.2f",curr_charge), &curr_charge, 0.0f, 200.0f);
            }


            
            DrawText(TextFormat("Particle: %d", test.get_size()),600,600,50, YELLOW);

            


        EndDrawing();

    }


    CloseWindow();
    return 0;
}