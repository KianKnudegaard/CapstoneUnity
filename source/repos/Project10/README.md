# Project 10: Advanced Shader Mapping

**Author:** Kian Knudegaard  
**Course:** [Course Name and Number]  

---

## Overview

Continuation of Project 9. Same checkerboard scene with upgraded per-object shaders:

| Object | Shader | Effect |
|---|---|---|
| Sphere | Environment Mapping | Reflective surface — reflects a procedural sky gradient |
| Cube | Parallax Mapping | Brick texture with UV offset for depth illusion |
| Cylinder | Bump Mapping | Brick texture with perturbed normals for surface detail |
| Floor | Procedural Checkerboard | Same as Project 9 |

---

## Textures

- `Bump-Picture.jpg` — RGB brick color texture (256×256, embedded as `brick_tex_data.h`)
- `Bump-Map.jpg` — Grayscale height map (256×256, embedded as `bump_map_data.h`)

---

## Camera Controls

| Key | Action |
|---|---|
| Arrow keys | Slide X / Y |
| Shift + Up/Down | Slide Z (in/out) |
| Ctrl + Arrows | Pitch / Yaw |
| `<` / `>` | Roll |
| R | Reset camera |
| ESC | Quit |

---

## Build

```bash
cd C:\Users\kianj\vcpkg
.\vcpkg install glfw3 glad glm

# Open Project10 in Visual Studio 2022 -> Build All
```

---

## Screenshot

![Scene](screenshots/project10.png)

---

## AI Assistance Disclosure

Portions of this project were developed with the assistance of an AI tool (Claude by Anthropic). Shader design and mathematical concepts are the author's own. AI assistance was used to help structure the code and documentation.
