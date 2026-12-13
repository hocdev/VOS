#include "cdos-text-applet.h"

G_DEFINE_TYPE (CdosTextApplet, cdos_text_applet, CDOS_TYPE_APPLET);

static void
cdos_text_applet_dispose (GObject *gobject)
{
    G_OBJECT_CLASS(cdos_text_applet_parent_class)->dispose(gobject);
}

static void
cdos_text_applet_finalize (GObject *gobject)
{

    G_OBJECT_CLASS(cdos_text_applet_parent_class)->finalize(gobject);
}

static void
cdos_text_applet_init (CdosTextApplet *self)
{
    //g_print ("%s\n", __func__);
    StLabel *applet_label = g_object_new (ST_TYPE_LABEL,
                "reactive", TRUE,
                "track-hover", TRUE,
                "style-class", "applet-label",
                NULL);
    self->applet_label = applet_label;
    ClutterActor *clutter_text = st_label_get_clutter_text (applet_label);
    clutter_text_set_ellipsize (CLUTTER_TEXT(clutter_text), PANGO_ELLIPSIZE_NONE);
    ClutterActor *applet_actor = CLUTTER_ACTOR (self);
    clutter_actor_add_child (applet_actor, CLUTTER_ACTOR(applet_label));
}

static void
cdos_text_applet_class_init (CdosTextAppletClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  object_class->finalize = cdos_text_applet_finalize;
  object_class->dispose = cdos_text_applet_dispose;
}

void
cdos_text_applet_set_applet_label (CdosTextApplet *text_applet, gchar *text)
{
  g_return_if_fail (CDOS_IS_TEXT_APPLET (text_applet));
  st_label_set_text (text_applet->applet_label, text);
}

CdosTextApplet *
cdos_text_applet_new (guint orientation, gfloat panel_height, gchar *instance_id)
{
  //g_print ("%s\n", __func__);

  CdosTextApplet *text_applet = g_object_new (CDOS_TYPE_TEXT_APPLET,
				"orientation", orientation,
                "instance-id", instance_id,
				NULL);

  /* //g_print ("[%s,test] panel-height: %f, instance_id: %s\n", __func__,
		cdos_applet_get_panel_height (CDOS_APPLET (text_applet)),
		cdos_applet_get_instance_id (CDOS_APPLET (text_applet)));
   */
  return text_applet;
}
