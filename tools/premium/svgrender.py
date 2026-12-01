"""Render SVG to a Pillow RGBA image through the system librsvg + cairo.

No Python packages beyond Pillow: librsvg and cairo are called through ctypes,
so the premium art pipeline needs nothing downloaded (Ubuntu ships both
libraries with the desktop and with GTK).
"""
import ctypes
from PIL import Image

_cairo = ctypes.CDLL("libcairo.so.2")
_rsvg = ctypes.CDLL("librsvg-2.so.2")
_gobj = ctypes.CDLL("libgobject-2.0.so.0")


class _Rect(ctypes.Structure):
    _fields_ = [("x", ctypes.c_double), ("y", ctypes.c_double),
                ("width", ctypes.c_double), ("height", ctypes.c_double)]


_rsvg.rsvg_handle_new_from_data.restype = ctypes.c_void_p
_rsvg.rsvg_handle_new_from_data.argtypes = [ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p]
_rsvg.rsvg_handle_render_document.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.POINTER(_Rect), ctypes.c_void_p]
_cairo.cairo_image_surface_create.restype = ctypes.c_void_p
_cairo.cairo_create.restype = ctypes.c_void_p
_cairo.cairo_create.argtypes = [ctypes.c_void_p]
_cairo.cairo_image_surface_get_data.restype = ctypes.POINTER(ctypes.c_ubyte)
_cairo.cairo_image_surface_get_data.argtypes = [ctypes.c_void_p]
_cairo.cairo_image_surface_get_stride.argtypes = [ctypes.c_void_p]
_cairo.cairo_surface_flush.argtypes = [ctypes.c_void_p]
_cairo.cairo_destroy.argtypes = [ctypes.c_void_p]
_cairo.cairo_surface_destroy.argtypes = [ctypes.c_void_p]
_gobj.g_object_unref.argtypes = [ctypes.c_void_p]


def render(svg, w, h):
    """svg: str or bytes. Returns an RGBA image of w x h (un-premultiplied)."""
    if isinstance(svg, str):
        svg = svg.encode("utf-8")
    err = ctypes.c_void_p()
    handle = _rsvg.rsvg_handle_new_from_data(svg, len(svg), ctypes.byref(err))
    if not handle:
        raise RuntimeError("librsvg could not parse the SVG")
    surf = _cairo.cairo_image_surface_create(0, w, h)  # CAIRO_FORMAT_ARGB32
    cr = _cairo.cairo_create(surf)
    try:
        vp = _Rect(0, 0, w, h)
        ok = _rsvg.rsvg_handle_render_document(handle, cr, ctypes.byref(vp), None)
        _cairo.cairo_surface_flush(surf)
        stride = _cairo.cairo_image_surface_get_stride(surf)
        data = ctypes.string_at(_cairo.cairo_image_surface_get_data(surf), stride * h)
        im = Image.frombuffer("RGBA", (w, h), data, "raw", "BGRa", stride, 1).copy()
    finally:
        _cairo.cairo_destroy(cr)
        _cairo.cairo_surface_destroy(surf)
        _gobj.g_object_unref(handle)
    if not ok:
        raise RuntimeError("librsvg failed to render the SVG")
    return im
