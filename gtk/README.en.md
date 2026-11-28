# EasyPaint GTK

This is a GTK 4 port of EasyPaint v0.2.0. It keeps the tools and pixel code
of the Hokku version, but uses a native GTK interface and a Russian gettext
translation. It does not need Hokku, Cosmoe or `hokku-lib`.

It differs from the Hokku package in the program name (`easypaint-gtk`), the
`.desktop` file, the translation directory and the localization format.
Settings are stored in `~/.config/easypaint/settings.ini`; the Hokku
`ui-font` file is not used here.

Save as has a list of file types: choosing one changes the extension in the
file name, and the file always gets the extension of the chosen type. Save
writes the same format again. A file with an unknown extension is saved as
PNG, as in the Hokku version. The types: `png`, `jpg`/`jpeg`/`jpe`, `bmp`, `tif`/`tiff`, `ico`, `gif`, `tga`,
`webp` (lossless), `ppm`/`pnm`. An image too big for an icon (over 256 x 256)
is saved as PNG. JPEG, BMP and PPM do not keep
transparency: the image is put on white. GIF keeps up to 256 colours exactly;
a picture with more colours is reduced to a fixed palette without dithering.
Everything gdk-pixbuf can read opens, and WebP through libwebp.

Printing to printers needs `libcups`; without it, printing to a file (PDF,
PostScript, SVG) and through `lpr` remain.

To build from the top of the repository (needs gtk4, giflib, libwebp and
gettext):

```
make -C gtk PREFIX=/usr
make -C gtk test
sudo make -C gtk PREFIX=/usr install
```
