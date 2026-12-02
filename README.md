# FlexKit
A small game engine focusing on power and flexibility. The goal is to make writing a performant game engine simpler and quickler with simple but powerful components. The engine is built around an ECS, a frame graph, and a work stealing work scheduler. Mainly supports Windows with WIP vulkan support for linux and android targets. 

external Dependencies
  * AngelScript
  * Boost 
  * Nvidia PhysX
  * DirectX 12
  * Vulkan
  *	stb_image
  * USD
  * Qt

Additional dependencies are pulled in automatically via git submodules.

## Build Instructions:

1. Clone vcpkg to a directory of your choice, and add a vpckg_root environment variable to directory.   
   git clone https://github.com/microsoft/vcpkg.git  
   (windows) 
      (cmd) setx vcpkg_root %cd%\vcpkg  
      (ps)  setx vcpkg_root $pwd\vcpkg  
   (linux) Add 'export vcpkg_root={vcpkg_directory}' to your .bashrc  
   run bootstrap.bat or bootstrap.sh depending on your platform.
##### Additional linux setup. 
  linux builds will require installing additional packages using the system package manager. 
  Required packages: 
    autoconf, autoconf-archive, automake, libxcb, libx11-xcb-dev, 
    libglu1-mesa-dev, libxrender-dev, libxi-dev,  libxkbcommon-dev, 
    libxkbcommon-x11-dev, libegl1-mesa-dev  

2. Clone FlexKit:  
  git clone https://github.com/TreePuncher/gamekit.git  
3. Configure using cmake:  
  cmake gamekit --preset "x64-debug"  
4. Build using cmake:  
  (windows) if using msvc to compile, first run vsvars64.bat, then run cmake to build the project  
    "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"  
    cmake -B gamekit --preset "x64-debug"  
  (linux)   
    cmake -B gamekit --preset "x64-debug"  

## Screenshots:
### PBR shading
![PBR Shading](/screenshots/sponza.jpg)
### Clustered light culling
![Clustered Light Culling](/screenshots/CLC.jpg)
### PCF Shadow Mapping
![PCF Shadow Mapping](/screenshots/PCFShadowMapping.jpg)
![Contact hardening with PCSS](/screenshots/PercentageCloserSoftShadows.jpg)
### Streaming Tiled Textures
![TextureStreaming And Tiled Resources](/screenshots/StreamingTiledTextures.jpg)
### Basic Profiler
![Basic in engine profiler](/screenshots/profiler.png)
### Editor written in Qt
![Editor](/screenshots/Editor.jpg)
### Terrain rendering
![Shaded](/screenshots/cbtTerrain.jpg)
![Wireframe](/screenshots/cbtTerrainWireframe.jpg)
