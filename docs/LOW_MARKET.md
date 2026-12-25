# Grand Theft Audio • Low Market, 2034

Find three vans by walking into the amber markers. Each discovery turns mint.
The map stays north-up. Your white dot has a small mint heading indicator.

Set `grand_theft_audio=yes` under [Games] in tapesister.ini, restart TapeSister,
then open F11 and press G or click G CITY. The default is no. The city runs in
its own modeless window and allocates the scene and frame buffers only on open.
Close with Escape to release them. Closing fades the vans out while project playback continues.

| Control | Action |
| --- | --- |
| W / S or up / down | Walk forward or backward |
| A / D | Sidestep |
| Left / right | Turn the follow camera and player together |
| Shift | Run |
| P | Start a guided walk from spawn or stop it. Moving takes over immediately. |
| R | Reset discoveries and return to spawn |
| 1 / 2 / 3 | Toggle the orange drone, teal percussion or plum FM bells |
| M | Mute all or bring all three back |
| B | Switch stereo / speaker array in TapeSister |
| H | Show controls and pause the walk |
| Esc | Dismiss help or close the preview |

The guided walk is a fixed tour. The camera switches to eye level when a wall
or vehicle would block it. The preview uses a 640×360 depth buffer and presents
at roughly 30 frames per second when the host keeps up. Minimizing pauses the
walk and rendering. Help and minimize leave audio running at the last position.

## Stage 05 listening walk

Press P in stereo with headphones. Follow the drone on your right, turn toward
the percussion on the cross street, then listen for the bells as you turn back.
Try muting two vans and turning in place. Each source uses TapeSister's
first-order Ambisonic point encoder. Distance reduces level and brightness.
The three parts share D and a 92 BPM clock independent of project transport.
Muted parts keep time. Finding a marker never restarts a part.

Stereo joins the FM route and SYNTH capture tap in live TapeSister playback.
The optional array route sends the horizontal W/X/Y field directly to the
speaker decoder. Enable FX Canvas and configure and enable Ambisonics first.
An unavailable array leaves the city silent. Press B again for stereo.
The separate preview uses stereo only. Driving, reflections, project export
and moving sources are outside this stage.

For a separate executable, configure a normal SDL build and run
`cmake --build build --target low_market`, then
`cmake --install build --component LowMarket --prefix market`.
Run LowMarket in that directory. Linux requires SDL2. The preview needs no
TapeSister project. Build low_market_tests and run
`ctest --test-dir build -R low_market --output-on-failure` for the headless walk.
