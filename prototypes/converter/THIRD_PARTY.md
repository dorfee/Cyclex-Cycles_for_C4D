# Blender icons

The standalone Cyclex Scene Converter mockup uses 15 SVG icons from the local
Blender source tree, release/datafiles/icons_svg. Blender Foundation and
contributors retain their original rights. The supplied Blender COPYING and
GPL license text are included under assets; no CC0 license is asserted.

Original SVG files are retained unmodified in assets/icons. Their source paths
and SHA-256 hashes are recorded in assets/icon-sources.json. The inline HTML
sprite removes editor metadata, prefixes internal IDs and uses currentColor
instead of white fills/strokes. Geometry and aspect ratios are retained.

The HTML/CSS/interaction glue is Cyclex project code. It has no Cinema bridge,
network dependency or runtime SVG rasterizer. No Blender editor code is copied.
