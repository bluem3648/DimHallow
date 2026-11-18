# UI source artwork

Generated using the built-in image generation tool. Original alpha is preserved. Runtime imports live under /Game/UI/SilentFog; icons use a 256px runtime cap. The individual icon prompts are recorded in ../../Docs/ui/drafts/dimhallow-silent-fog-v2/README.md.

## Title backdrop prompt

Create a 16:9 cinematic background plate for DimHallow horror game title screen. Dark midnight woodland, ancient tall trees, cold blue gray moonlit fog, a narrow wet forest trail with rustic broken wooden fence leading toward a barely visible cabin deep in right-center. Photorealistic Unreal Engine horror atmosphere, dense believable ground foliage and depth, soft moon high center right, near-black left third with subtle silhouetted trees reserved for UI overlay. Muted bone-white moon highlights, no saturated colors. Elegant ominous stillness. Full bleed landscape. NO text, letters, logos, UI, menus, borders, characters, weapons or watermark. Background art only.

## Map pictures

map-forbidden-forest.png is the loading screen picture for Forbidden Forest (/Game/UI/Loading/T_Map_ForbiddenForest). It is made from title-forest.png by make-map-forbidden-forest.ps1: a mirrored crop on the cabin and trail, a colder green grade, low fog and a vignette. Rerun it with `.\make-map-forbidden-forest.ps1 title-forest.png map-forbidden-forest.png` and reimport the texture.
