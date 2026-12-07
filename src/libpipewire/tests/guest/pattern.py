#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
# Fullscreen pattern: four quadrants red, green, blue and white, plus a small square in the centre that
# blinks so that the compositor keeps producing damage (screen casts deliver frames on damage). Only the
# square's rectangle is invalidated, so a software-composited headless KWin is not redrawing the whole
# screen on every blink.
import gi

gi.require_version("Gtk", "3.0")
gi.require_version("GdkPixbuf", "2.0")
from gi.repository import Gtk, GdkPixbuf, GLib

WIDTH, HEIGHT = 1280, 720
COLORS = ((255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 255))
SQUARE_SIZE = 40
SQUARE_X, SQUARE_Y = WIDTH // 2 - SQUARE_SIZE // 2, HEIGHT // 2 - SQUARE_SIZE // 2
state = {"on": False}

pixels = bytearray(WIDTH * HEIGHT * 3)
for y in range(HEIGHT):
    quadrant_y = (y >= HEIGHT // 2) * 2
    row = y * WIDTH * 3
    for x in range(WIDTH):
        offset = row + x * 3
        pixels[offset:offset + 3] = bytes(COLORS[quadrant_y + (x >= WIDTH // 2)])
pattern = GdkPixbuf.Pixbuf.new_from_bytes(
    GLib.Bytes.new(bytes(pixels)), GdkPixbuf.Colorspace.RGB, False, 8,
    WIDTH, HEIGHT, WIDTH * 3)

squares = []
for value in (0, 255):
    block = bytes([value]) * (SQUARE_SIZE * SQUARE_SIZE * 3)
    squares.append(GdkPixbuf.Pixbuf.new_from_bytes(
        GLib.Bytes.new(block), GdkPixbuf.Colorspace.RGB, False, 8,
        SQUARE_SIZE, SQUARE_SIZE, SQUARE_SIZE * 3))

window = Gtk.Window()
image = Gtk.Image.new_from_pixbuf(pattern)
window.add(image)
window.fullscreen()
window.show_all()


def tick():
    state["on"] = not state["on"]
    squares[state["on"]].copy_area(0, 0, SQUARE_SIZE, SQUARE_SIZE,
                                  pattern, SQUARE_X, SQUARE_Y)
    image.queue_draw_area(SQUARE_X, SQUARE_Y, SQUARE_SIZE, SQUARE_SIZE)
    return True


GLib.timeout_add(500, tick)
Gtk.main()
