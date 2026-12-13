//
// Created by zhangtao on 16-3-15.
// source:edgeFlip.js

#ifndef __CDOS_EDGE_FLIPPER_H__
#define __CDOS_EDGE_FLIPPER_H__

#include <glib-object.h>
#define CDOS_TYPE_EDGE_FLIPPER (cdos_edge_flipper_get_type ())
#define CDOS_EDIG_FLIPPER(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), CDOS_TYPE_EDGE_FLIPPER, CdosEdgeFlipper))
#define CDOS_IS_EDIG_FLIPPER(obj) (G_TYPE_CHECK_INSTANCE_TYPE ((obj), CDOS_TYPE_EDGE_FLIPPER))
#define CDOS_EDIG_FLIPPER_CLASS(klass) (G_TYPE_CHECK_CLASS_CAST ((klass), CDOS_TYPE_EDGE_FLIPPER, CdosEdgeFlipperClass))
#define CDOS_IS_EDIG_FLIPPER_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE ((obj), CDOS_TYPE_EDGE_FLIPPER))
#define CDOS_EDIG_FLIPPER_GET_CLASS(obj)                                                                               \
    (G_TYPE_INSTANCE_GET_CLASS ((obj), CDOS_TYPE_EDGE_FLIPPER, CdosEdgeFlipperClass))
typedef struct _CdosEdgeFlipper CdosEdgeFlipper;
typedef struct _CdosEdgeFlipperClass CdosEdgeFlipperClass;

typedef struct _CdosEdgeFlipperPrivate CdosEdgeFlipperPrivate;

struct _CdosEdgeFlipper
{
    GObject parent;
    /*private*/
    CdosEdgeFlipperPrivate *priv;
};
struct _CdosEdgeFlipperClass
{
    GObjectClass parent_class;
    /*public*/
};

GType cdos_edge_flipper_get_type (void);

CdosEdgeFlipper *cdos_edge_flipper_new (StSide side);

// getter and setter list;
StSide cdos_edge_flipper_get_side (CdosEdgeFlipper *self);

void cdos_edge_flipper_set_side (CdosEdgeFlipper *self, StSide side);

gboolean cdos_edge_flipper_get_enabled (CdosEdgeFlipper *self);

void cdos_edge_flipper_set_enabled (CdosEdgeFlipper *self, gboolean enabled);

guint cdos_edge_flipper_get_delay (CdosEdgeFlipper *self);

void cdos_edge_flipper_set_delay (CdosEdgeFlipper *self, guint delay);

gboolean cdos_edge_flipper_get_entered (CdosEdgeFlipper *self);

void cdos_edge_flipper_set_entered (CdosEdgeFlipper *self, gboolean entered);

gboolean cdos_edge_flipper_get_activated (CdosEdgeFlipper *self);

void cdos_edge_flipper_set_activated (CdosEdgeFlipper *self, gboolean activated);

gint cdos_edge_flipper_get_x_mouse (CdosEdgeFlipper *self);

gint cdos_edge_flipper_get_y_mouse (CdosEdgeFlipper *self);

#endif //__DEV_CDOS_EDGE_FLIPPER_H__
