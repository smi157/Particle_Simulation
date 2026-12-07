# Particle_Simulation


**Work In Progress**


**AI did most of the math calculations for verlet integration and impulse calculations. Other stuff like code structures, code logic, and optimizations are done by me.**



## Optimizations
- SIMD vectorization 
- Hierarchical grid




## TO-DO

- Collision(Particle to particle and wall to particle) and grid system(Hierarchical grid) {X}
- Sliders for the current particle that will be added(mass,charge, radius, velocity, acceleration, etc...) {X}
- Add fluid and gas sim. {}
- Add 3D and 2D sim {X}
- Normal kinematics equations{X} , spring{} , centripedal force{}, electromagnetic {}
- get xyz data from accelerometer and treat the simulation window as a box, when xyz values changes the box moves. {}
- Add both CUDA and compute shaders{}





## COMPILE




Raygui source code can be found here: https://github.com/raysan5/raygui

Raylib source code can be found here: https://github.com/raysan5/raylib




**If the raylib library was installed globally and Raygui was compiled from the source code:**

- g++ main.cpp -o test -I"Raygui src folder path" -L"Raygui folder path" -lraylib

- If the raylib was also compiled from source, it can be linked to the end.



## Mistakes


- I first used a spatial grid, but when I added some particles that varied in size, the grid was reconstructed using the radius of the bigger particle and the smaller particles that are very far apart started to get into the same cell, and they were also checked for collision. Switched to a multi-level spatial grid, I also think an AABB tree can be used, but I think it is often used for simulation where objects have a large gap between them, so I do not need it.