# Space Giraffe

The main level pass sends a perspective transform in vertex shader registers c0 through c3. I match clip Z against `(W - 100) × 100/99` before changing the projection.



I identify the 3D camera from its depth relation and check that the vertex shader actually reads its matrix rows. The game projects some ribbons before uploading them. For those I undo its depth transform and project each vertex again with the same tracked camera as the web. I keep the game's texture transforms. I draw each 3D batch into the left and right halves of one 4320 × 2160 colour and depth target, applying each eye's tracked position, orientation and asymmetric field of view. I keep the projection upright and use 450 game units per metre.

The web, player, enemies and other perspective geometry render separately for each eye. I run the game's 512 × 512 Neon render targets at 768 × 768 and the 800 × 600 composite at 1200 × 900. I capture the final scene draw on a separate surface before the remaining prompts. The panel stays available for menus and instructions. I align the scene with the web's original sightlines and extend the edge colour around the sides.

Space Giraffe gives me the finished Neon picture here. In the standalone visualiser I can follow individual effects through the original mix. Here I estimate depth from the light in each part of the picture. I move the image along the web's original sightlines so the ridges come forward without moving the centre of the web. A bright flash can change colour straight away. I limit how fast it can change depth.

I keep one second of the Neon image in a 24 × 18 light grid. Each point sends a thread of light past you. The thread starts on the moving image and follows its original path by the time it reaches you. A bright change sends a faster wake curling away from it. The two eyes share the same paths and history. I soften the edges and use screen blending to keep the web visible through bright streaks. The game still clips some of its own artwork at the source. The colour outside that area is an extension.

I use [DXVK's Vulkan interfaces](https://github.com/doitsujin/dxvk/blob/v3.2.1/src/d3d9/d3d9_interfaces.h) to copy the two halves on the GPU into sRGB OpenXR swapchains. The wrapper restores the original target, viewport, shader rows and depth surface before the game draws anything else. The normal build never reads the eyes back to the CPU.

The original game advances at 60 Hz. At 120 Hz I submit each eye pair twice with its original poses so the compositor can reproject it between ticks.

## Gridrunner Revolution

I draw the 4:3 playfield at 1600 × 1200. I use a 112 × 64 grid to estimate depth in the mirrored feedback from local contrast and recent colour changes. Both eyes sample the same mesh.

I keep the Gridrunner playfield at 1.46 m. The grid and sharp arrowheads share a 64 × 64 texture. The game draws each sheep with 191 individual points. The hull centre and plasma stay with the targets on that plane. The game's collision and scoring logic is unchanged.

The game gives its points the same Z value of 200. I found that a single draw could hold 11 separate explosions. I split those into groups of 400 and use each group's fade to expand a ball of sparks. The front can reach about 66 cm towards you and the back can travel about 40 cm behind the grid. Each point keeps the same direction as older bursts disappear. The expanding ring lifts off the board while the white pickup particles fold back into the ship.

The opening ship's dotted V is part of its sprite. I follow its rotation and size from the nose. The tips sweep back about 21 cm at normal size. When the ship forms, its enlarged dots come forward and settle into the hull. The surrounding 600 white sparks now have depth throughout the approach. The old calculation assumed a pickup, so it left the start of a longer spawn flat. The exhaust fans out behind the ship. Enemy trails recede as they fade.

At the end of a level the sheep turn upside down to count the bonus. I follow each one's height as it peels off the line and comes towards you. I split its light between the front and back of the wool so you can still see the whole body from the side. Collectible sheep stay close to the grid. I batch the individual dots into one draw for both eyes.

I use four points a quarter turn apart to find the centre of the black hole. The particles spiral around it at different inclinations. Some peel away towards you. I keep the sun's glow on the board so you can still aim at it. Sometimes the game sends the 100 particles in the same draw as one or more 400-point showers. I saw that happen three times in 47 samples of an open hole. The pickup wave has the same shape, so I also check the point size before splitting a draw.

The big pickup numbers and Hyper Scoring message drift towards you as they fade. I use the same depth for every part of a message, including the little multiplier. The digits that spin out of the bonus sheep start about 26 cm above the board and drop onto the score over the game's ten ticks. The counter stays put.

The sun has its own red spiral. I also found smaller sprays of 20 sparks around it. I use each spray's spread to send its sparks out on both sides of the grid. That keeps them moving smoothly when the game flashes individual pixels white. The same effect works wherever the game emits those sparks. I keep the arrows on the grid as they curve round the sun.

I also split up the debris when several things explode at once. A draw with 1,200 points can hold three large bursts, four smaller ones or 60 fine sprays. I check which pixels share a colour and fade before I split them. For the coloured showers I use the horizontal motion of the first five pixels to find where each one starts. The expanding shockwave bends through the grid.

The rotating rings and the incoming pairs of sprites have depth too. I draw the broad pickup flash directly into each eye so the 4:3 surface can't cut it off. The effects can keep going beyond the grid until the game retires them. I keep the boundary for live shots.

I track the two glow points at the centre of the ship just before its exhaust draw. The game writes those points into a dynamic vertex buffer. I take their position during the existing upload and use the same projection as the sprite shader. That keeps the laser on the ship through turns and ship changes. The hand target feeds the movement axes, leaving the game in charge of collisions. The drawing pattern depends on the pinned Steam build.

## How I tested it

The host checks cover camera projection and pointing. I also sampled the original point records before Gridrunner unlocked its buffer. The minimum alpha of the first eight points matched the minimum across all 400 in each of 292 bursts. I use `tests/eye_disparity.py` with NumPy to measure horizontal shifts and vertical mismatch in eye captures.
