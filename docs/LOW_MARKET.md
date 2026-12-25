# Grand Theft Audio • Low Market, 2034

Find three vans by walking into the amber markers. Each discovery turns mint.
The map stays north-up. Your white dot has a small mint heading indicator.

Set `grand_theft_audio=yes` under [Games] in tapesister.ini, restart TapeSister,
then open F11 and press G or click G CITY. The default is no. The city runs in
its own modeless window and allocates the scene and frame buffers only on open.
Close with Escape to release them. Existing project audio continues unchanged.

| Control | Action |
| --- | --- |
| W / S or up / down | Walk forward or backward |
| A / D | Sidestep |
| Left / right | Turn the follow camera and player together |
| Shift | Run |
| P | Start a guided walk from spawn or stop it. Moving takes over immediately. |
| R | Reset discoveries and return to spawn |
| H | Show controls and pause the walk |
| Esc | Dismiss help or close the preview |

The guided walk is a fixed tour. The camera switches to eye level when a wall
or vehicle would block it. The preview uses a 640×360 depth buffer and presents
at roughly 30 frames per second when the host keeps up. Minimizing pauses the
walk and rendering. The city is silent in this stage. The speaker vans are
landmarks. Driving, moving audio sources and project routing are future work.

For a separate executable, configure a normal SDL build and run
`cmake --build build --target low_market`, then
`cmake --install build --component LowMarket --prefix market`.
Run LowMarket in that directory. Linux requires SDL2. The preview needs no
TapeSister project. Build low_market_tests and run
`ctest --test-dir build -R low_market --output-on-failure` for the headless walk.
