# Sample models

All files here are generated (see the script in this repository's history) and
are in the public domain.

| File | What |
|---|---|
| `blob.obj` | a smooth closed surface with varied curvature (2562 vertices) |
| `torus.obj` | a torus given as quadrilaterals |
| `bump.bzr` | a Bézier surface of degree 4 x 4 |
| `saddle.bzr` | a biquadratic Bézier saddle |

`.bzr` is the Bézier surface format of [geo-framework](https://github.com/salvipeter/geo-framework):
two integers `n m` (the degrees), then `(n+1)(m+1)` control points `x y z`, row by row.
