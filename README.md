# applet-simple3d

A minimal 3D viewer for triangle meshes and Bézier surfaces that runs in the
browser. It is a port of Peter Salvi's
[geo-framework](https://github.com/salvipeter/geo-framework) — same features,
same keys — built on [applet-framework](https://github.com/VaitkusM/applet-framework).

**Open it:** <https://vaitkusm.github.io/applet-simple3d/>

## Features

- Meshes in OBJ, PLY, STL and OFF format; Bézier surfaces in `.bzr` format.
  Open a file (it replaces the scene), import one (it is added), or drop files
  onto the page. *File > Recent* lists the last twenty files, also those of
  earlier sessions: the list is kept on your computer, with the files'
  contents (a page cannot be given a path to reopen), in the browser's
  storage for this page — files above 512 kB for the session only. The *x*
  before a file takes it off the list, *Clear this list* empties it. (From
  scripts: the command `recent`.)
- Shading: plain, mean curvature, Gauss curvature, slicing, isophotes,
  environment map; solid and wireframe display; control nets.
- Curvature range: automatic (symmetric, ignoring a cutoff ratio of extreme
  values) or set by hand.
- Editing: move mesh vertices and control points along an axis or in the
  screen plane; curvature and the tessellation update while dragging.
- Perspective and orthographic projection, views along the axes.
- Appearance: control points as small spheres and control nets as thin
  cylinders (or flat dots and lines), with adjustable sizes and colours;
  adjustable opacity of the surface and of the control structure.

| Key | Action | Key | Action |
|---|---|---|---|
| `P` | plain shading | `C` | control net on / off |
| `M` | mean curvature map | `S` | solid on / off |
| `G` | Gauss curvature map | `W` | wireframe on / off |
| `L` | slicing map | `O` | orthographic projection |
| `+` `-` | slicing density ×2, ÷2 | `X` `Y` `Z` | look along an axis |
| `*` | slice along the view direction | `F` | fit the view |
| `I` | isophote lines | `R` | reload, discarding edits |
| `E` | environment map | `Ctrl+O` / `Ctrl+I` | open / import |

**Mouse:** drag rotates, right-drag pans, the wheel zooms. **Editing:**
Shift-click a mesh vertex (while the wireframe is shown) or a control point
(while the control net is shown), then Shift-drag one of the arrows, or
Ctrl-drag (Cmd-drag on macOS) to move in the screen plane. On touch screens
turn on *Tap selects*.

## Embedding and links

Load models by URL with `?file=`, and hide the sidebar with `&embed`:

```html
<iframe src="https://vaitkusm.github.io/applet-simple3d/?embed&file=https://example.org/model.obj"
        width="640" height="480" style="border: 0" allow="fullscreen"></iframe>
```

The server of the model must allow cross-origin requests. The applet can also
be scripted from JavaScript, Python and Julia; see the framework's
[scripting guide](https://github.com/VaitkusM/applet-framework/blob/main/docs/scripting.md).
To try it, add `?python` to the applet's address: `app.help()` there says how
a command is called and lists them, `app.help("mesh.set")` describes one with
its arguments and an example.

## Differences from geo-framework

- Gauss curvature map, OFF files, several ways to load files, touch editing.
- With a point selected, Shift-clicking another point selects that one
  directly (the original needs a click on empty space first).
- `=`, `-` and `8` on the main keyboard act like keypad `+`, `-` and `*`, for
  keyboards without a keypad.
- Isophotes are computed in the shader (identical rings, 4° wide) instead of
  being read from a texture.
- *Reload* restores the models from the file contents read when they were
  loaded; a browser cannot re-read a local file.
- The optional CGAL jet-fitting of the original is not included.

## Building

```sh
git clone --recurse-submodules https://github.com/VaitkusM/applet-simple3d && cd applet-simple3d

cmake --preset native && cmake --build --preset native      # desktop
./build/native/applet-simple3d data/torus.obj

extern/applet-framework/tools/setup-emsdk.sh                # once
source extern/applet-framework/tools/env.sh
cmake --preset web && cmake --build --preset web            # browser
python3 -m http.server -d build/web/dist/applet-simple3d    # http://localhost:8000
```

The whole applet is [`src/main.cc`](src/main.cc). To develop the framework at
the same time, configure with `-DAF_FRAMEWORK_DIR=/path/to/applet-framework`.

## Licence

MIT, see [LICENSE](LICENSE). The environment map and the original design are
from geo-framework (MIT, © 2023 Peter Salvi).
