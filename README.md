# gorilla-asset

C++ asset manager and host cookers for live asset reload and pre-cooked packages. The host tool library imports static GLB meshes, common images, and cubemaps. The runtime library loads the cooked formats and retains the last successful asset during live recooking.

Run `./build.sh test` or `build.bat test` to check packaged loads, live reload and the cooked mesh format. Set `GORILLA_ASSET_TOOLS=OFF` in CMake for a runtime-only build.
