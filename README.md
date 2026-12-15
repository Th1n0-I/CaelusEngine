# Caelus
Caelus is a game engine focused on rendering large scale scenes. Such as the entire solar system. To do so it employs multiple methods that improve precision, such as reverse-z depth buffer, camera relative rendering, and world positions in doubles.

![Caelus](Docs/EarthAndMoon.png)

## Features

- The solar system: The sun, all 8 planets, 20 major moons. Using Keplerian orbits on rails to mimic real orbital motion while keeping time warp cheap.
- Physically based atmospheres: Ray marched atmospheres using a combination of techniques from papers like [Precomputed Atmospheric Scattering: a New Implementation](https://ebruneton.github.io/precomputed_atmospheric_scattering/) and [A Scalable and Production Ready Sky and Atmosphere Rendering Technique](https://onlinelibrary.wiley.com/doi/abs/10.1111/cgf.14050).
- Eclipses: Analytic eclipse shadows that affect both terrain and atmospheres. Bodies are culled based on if it's possible for them to produce an eclipse and then sent to a uniform buffer to be used by the GPU.
- Terrain (WIP): A terrain system built on quadtrees on a cube sphere. Currently only exists on earth and uses fully procedural height, in the future it will read heightmaps for large details and use noise for smaller details.

## Rendering
When choosing a graphics API I had a couple of choices. The big ones were: Vulkan, DirectX 12, and OpenGL. I decided not to use OpenGL as it is pretty outdated and Khronos group, who made both OpenGL and Vulkan, is focused on Vulkan. And I chose not to use DirectX 12 since it is exclusive to Windows and Xbox, and I want cross platform compatibility.

## Working at solar system scale

### 64-bit world positons
Normal floats are stored as 32 bits in a way that gives them higher precision at small values, which is normally enough for rendering smaller scenes, but when rendering an entire solar system you need the same precision at the sun as at Jupiter, which is why Caelus stores world positions as 64 bit doubles. 64 bits allow numbers to remain precise at huge values. At Neptune, the difference is 500km between floats and about a millimeter between doubles.

### camera relative rendering
Using doubles for storing world positions works fine until you actually have to render it, since the GPU cannot use doubles, only floats. So to solve this problems everything is moved so that the camera is at origin. This means that objects close to the camera have low values and thus have high precision in floats. This allows geometry to remain precise no matter where in the solar system you are.

### Reverse-z Depth buffer
Normally the depth buffer stores 0 as the near plane and 1 as a set far plane. All the geometry that is too close or too far get discarded of. While you could crank the far plane out to billions of kilometers this would cause a loss of precision. The depth buffer also stores lower values more precisely like floats. To solve this problem we flip it, and change it to be 32 bits. The precision difference in floats and the depth buffer roughly cancel out which gives us a roughly uniform depth buffer. The final thing we change is making the far plane infinitely far away, which means that no geometry gets cut because it is too far away.

## Building
Caelus is currently not available to build as it would need you to download textures and because it isn't in a ready state, and I would rather make it available because I want to share it than because I feel that it is necessary.

## Roadmap
- Terrain: frustrum and horizon culling, fixing cracks between LOD levels, terrain on more bodies, and reading heightmap data.
- Oceans, clouds, and rings.
- Gameplay elements.

## Gallery
![Earth terrain](Docs/EarthTerrainTesting.png)
![SaturnDoubleEclipse](Docs/SaturnDoubleEclipse.png)
![Venus](Docs/Venus.png)
