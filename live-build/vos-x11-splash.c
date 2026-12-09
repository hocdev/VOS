#include <X11/Xlib.h>
#include <cairo/cairo-xlib.h>
#include <stdio.h>

#define LOGO "/usr/share/plymouth/themes/voslogo/voslogo/VOS.png"

int
main(void)
{
    Display *display = XOpenDisplay(NULL);
    if (!display) {
        fputs("vos-x11-splash: cannot open the LightDM display\n", stderr);
        return 0;
    }

    cairo_surface_t *logo = cairo_image_surface_create_from_png(LOGO);
    const cairo_status_t logo_status = cairo_surface_status(logo);
    if (logo_status != CAIRO_STATUS_SUCCESS)
        fprintf(stderr, "vos-x11-splash: %s: %s\n", LOGO, cairo_status_to_string(logo_status));

    for (int screen = 0; screen < ScreenCount(display); ++screen) {
        const Window root = RootWindow(display, screen);
        const int width = DisplayWidth(display, screen);
        const int height = DisplayHeight(display, screen);
        const Pixmap pixmap = XCreatePixmap(display, root, width, height,
                                            DefaultDepth(display, screen));
        cairo_surface_t *surface = cairo_xlib_surface_create(display, pixmap,
                                                              DefaultVisual(display, screen),
                                                              width, height);
        cairo_t *cr = cairo_create(surface);
        cairo_set_source_rgb(cr, 10.0 / 255, 26.0 / 255, 40.0 / 255);
        cairo_paint(cr);

        if (logo_status == CAIRO_STATUS_SUCCESS) {
            const int logo_width = cairo_image_surface_get_width(logo);
            const int logo_height = cairo_image_surface_get_height(logo);
            const double scale_x = (double)width / logo_width;
            const double scale_y = height * 0.56 / logo_height;
            const double scale = scale_x < scale_y ? scale_x : scale_y;
            const double fit = scale < 1.0 ? scale : 1.0;
            cairo_translate(cr, (width - logo_width * fit) / 2,
                            height * 0.28 - logo_height * fit / 2);
            cairo_scale(cr, fit, fit);
            cairo_set_source_surface(cr, logo, 0, 0);
            cairo_paint(cr);
        }

        const cairo_status_t status = cairo_status(cr);
        cairo_destroy(cr);
        cairo_surface_flush(surface);
        cairo_surface_destroy(surface);
        if (status == CAIRO_STATUS_SUCCESS) {
            XSetWindowBackgroundPixmap(display, root, pixmap);
            XClearWindow(display, root);
        } else {
            fprintf(stderr, "vos-x11-splash: %s\n", cairo_status_to_string(status));
        }
        XFreePixmap(display, pixmap);
    }

    cairo_surface_destroy(logo);
    XCloseDisplay(display);
    return 0;
}
