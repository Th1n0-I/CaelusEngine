# Caelus
Caelus is a semi-accurate simulation of the solar system in which you can explore the solar system and different visual phenomena. Caelus is built in my own engine made for large scale rendering, such as the whole solar system, and quite a lot of techniques went into making that possible.

![Caelus](Docs/EarthAndMoon.png)

## Features

- The solar system: The sun, all 8 planets, 20 major moons. Using Keplerian orbits on rails to mimic real orbital motion while keeping time warp cheap.
- Physically based atmospheres: Ray marched atmospheres using a combination of techniques from papers like [Precomputed Atmospheric Scattering: a New Implementation](https://ebruneton.github.io/precomputed_atmospheric_scattering/) and [A Scalable and Production Ready Sky and Atmosphere Rendering Technique](https://onlinelibrary.wiley.com/doi/abs/10.1111/cgf.14050).
- Eclipses: Analytic eclipse shadows that affect both terrain and atmospheres. Bodies are culled based on if it's possible for them to produce an eclipse and then sent to a uniform buffer to be used by the GPU.
- Terrain (WIP): A terrain system built on quadtrees on a cube sphere. Uses real world data to create realistic terrain. Currently exists on the Earth, the Moon, and Mars. In the future I want to add procedural details since data isn't available for small details.
- Oceans (WIP): A basic ocean system, which is a copy of the terrain system but instead of being displaced based on height data the plan is either basic gerstner waves or an FFT but right now it is a smooth sphere with accurate lighting.

## Rendering
When choosing a graphics API I had a couple of choices. The big ones were: Vulkan, DirectX 12, and OpenGL. I decided not to use OpenGL as it is pretty outdated and Khronos group, who made both OpenGL and Vulkan, is focused on Vulkan. And I chose not to use DirectX 12 since it is exclusive to Windows and Xbox, and I want cross platform compatibility.

## Working at solar system scale

### 64-bit world positons
Normal floats are stored as 32 bits in a way that gives them higher precision at small values, which is normally enough for rendering smaller scenes, but when rendering an entire solar system you need the same precision at the sun as at Jupiter, which is why Caelus stores world positions as 64 bit doubles. 64 bits allow numbers to remain precise at huge values. At Neptune, the difference is 500km between floats and about a millimeter between doubles.

### camera relative rendering
Using doubles for storing world positions works fine until you actually have to render it, since the GPU cannot use doubles, only floats. So to solve this problems everything is moved so that the camera is at origin. This means that objects close to the camera have low values and thus have high precision in floats. This allows geometry to remain precise no matter where in the solar system you are.

### Reverse-z Depth buffer
Normally the depth buffer stores 0 as the near plane and 1 as a set far plane. All the geometry that is too close or too far get discarded of. While you could crank the far plane out to billions of kilometers this would cause a loss of precision. The depth buffer also stores lower values more precisely like floats. To solve this problem we flip it, and change it to be 32 bits. The precision difference in floats and the depth buffer roughly cancel out which gives us a roughly uniform depth buffer. The final thing we change is making the far plane infinitely far away, which means that no geometry gets cut because it is too far away.

## Want to play it? 
Caelus is available to download for Windows on itch.

## AI declaration
AI was used to learn new concepts and to help debug, no art is made by AI.

## Roadmap
- More gameplay elements.
- Terrain: frustrum and horizon culling, fixing cracks between LOD levels, terrain on more bodies, and procedural details.
- clouds and rings.


## Gallery
![Earth terrain](Docs/EarthTerrainTesting.png)
![SaturnDoubleEclipse](Docs/SaturnDoubleEclipse.png)
![Venus](Docs/Venus.png)
