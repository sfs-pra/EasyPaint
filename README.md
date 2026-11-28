EasyPaint for GTK 4
=================

[Русский](README.ru.md)

EasyPaint is a simple bitmap graphics editor in the spirit of MS Paint. This
branch is its GTK 4 port: the tools and the pixel code of
[idumych/EasyPaint](https://github.com/idumych/EasyPaint) (the Haiku version
of [Gr1N/EasyPaint](https://github.com/Gr1N/EasyPaint)) with a native GTK 4
interface. The GTK 3 port is in the
[easypaint-gtk3](https://github.com/sfs-pra/EasyPaint/tree/easypaint-gtk3) branch.

## Screenshots

![EasyPaint for GTK 4, with a selection around the tree](docs/screenshots/gtk4-main.png)

A selection around the tree, ready to move, scale or copy.

![The text tool](docs/screenshots/gtk4-text.png)

The text tool draws on the image as you type in its window.

Features
--------

- **Tools:** selection, eraser, colour picker, magnifier, pen, line, spray,
  flood fill, rectangle, ellipse, curve and text; Ctrl+1 to Ctrl+0 choose the
  first ten. The primary mouse button draws in the primary colour, the
  secondary button in the secondary colour; rectangles and ellipses drawn
  with the secondary button are filled. Control-click works as the secondary
  button.
- **Selections** can be moved, scaled with their corner grip, cut, copied,
  pasted and deleted; right-click one for a menu. A picture pasted from the
  clipboard that is bigger than the canvas makes the canvas grow.
- **Effects:** gray, negative, binarization, gamma, Gaussian blur, sharpen,
  and a custom 3×3 convolution with a preview.
- **Image:** scale the image (smoothed), resize the canvas (also by dragging
  the grip at its bottom-right corner), rotate.
- **View:** zoom from 25% to 1600%, fit to window, Ctrl+wheel; the middle
  button, or Space with the left one, moves the picture.
- **Files:** Save as has a list of types: PNG, JPEG, BMP, TIFF, ICO, GIF,
  TGA, WebP (lossless) and PPM; the extension follows the chosen type.
  Everything gdk-pixbuf can read opens, and WebP. Recent files.
- Undo and redo, autosave, printing (printers need `libcups`; printing to a
  PDF, PostScript or SVG file works without it), Russian translation.

Settings are kept in `~/.config/easypaint/settings.ini`.

Installing
----------

Arch Linux: the `easypaint-gtk4` package in the AUR. It conflicts with
`easypaint-gtk3`: both install `/usr/bin/easypaint-gtk`.

Building
--------

Needs GTK 4, giflib, libwebp and gettext:

    make -C gtk PREFIX=/usr                 # builds gtk/easypaint-gtk
    make -C gtk test                        # unit tests, no display needed
    make -C gtk smoke                       # interface test under Xvfb
    sudo make -C gtk PREFIX=/usr install

The pixel code is shared with the Haiku version in `src/core`; the GTK
interface is in `gtk/`.

License
-------

MIT, as the original. See `LICENSE`, `AUTHORS` and `THANKS`.
