#include "recipes.hpp"

#include "glb.hpp"
#include "texture.hpp"

namespace Gorilla::Asset
{
    std::span<const CookRecipe> asset_cook_recipes()
    {
        static const CookRecipe recipes[]{
            {".glb", cook_glb},
            {".cmb", cook_cubemap, cubemap_faces},
            {".bmp", cook_texture},
            {".gif", cook_texture},
            {".jpg", cook_texture},
            {".jpeg", cook_texture},
            {".png", cook_texture},
            {".ppm", cook_texture},
            {".psd", cook_texture},
            {".tga", cook_texture}
        };
        return recipes;
    }
}
