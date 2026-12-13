
#include <clutter/clutter.h>
#include <math.h>

#include "cdos-window-utils.h"
#include <meta/meta-window-actor.h>
#include <meta/display.h>

#define META_LIST_DEFAULT 0
typedef struct
{
    ClutterActor *t;
    gfloat x;
    gfloat y;
    gfloat w;
    gfloat h;

} TextureObj;

// Creates scaled clones of metaWindow and its transients,
// keeping their relative size to each other.
// When scaled, all clones are made to fit in width and height
// if neither width nor height is given, windows are not scaled
/**
 * ClutterFixedLayout
 **/
GList *
cdos_create_window_clone (MetaWindow *metaWindow,
                          gfloat width,
                          gfloat height,
                          gboolean withTransients,
                          gboolean withPositions)
{
   /* TODO */
    GList *clones = NULL;
    MetaWindowActor *metaWindowActor;

    gfloat windowWidth, windowHeight;
    gfloat x, y;

    // if (meta_window_get_transient_for (metaWindow))
    //    return NULL;

    metaWindowActor = META_WINDOW_ACTOR (meta_window_get_compositor_private (metaWindow));

    if (!metaWindowActor)
    {
        return NULL;
    }

    clutter_actor_get_size (CLUTTER_ACTOR (metaWindowActor), &windowWidth, &windowHeight);

    clutter_actor_get_position (CLUTTER_ACTOR (metaWindowActor), &x, &y);

    return clones;
}
