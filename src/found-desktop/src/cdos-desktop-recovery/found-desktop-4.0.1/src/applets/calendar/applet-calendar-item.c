#include <glib/gi18n.h>
#include "common.h"
#include "cdos-tooltip.h"
#include "applet-calendar-item.h"

struct _AppletCalendarItemPrivate
{
    CalendarItemOption option;
    int data;

    StLabel *label;
    StLabel *lunar_label;
    StLabel *rest_label;
    StWidget *festival_dot;
};

G_DEFINE_TYPE_WITH_PRIVATE (AppletCalendarItem, applet_calendar_item, ST_TYPE_WIDGET)

static void
applet_calendar_item_get_preferred_width (ClutterActor *actor,
                                          gfloat        for_height,
                                          gfloat       *min_width,
                                          gfloat       *nat_width)
{
    StThemeNode *theme_node = st_widget_get_theme_node ((StWidget *)actor);
    st_theme_node_adjust_for_height (theme_node, &for_height);

    gfloat min_label_width, nat_label_width;

    AppletCalendarItem *self = APPLET_CALENDAR_ITEM (actor);
    clutter_actor_get_preferred_width ((ClutterActor *)self->priv->label,
                                       for_height,
                                       &min_label_width,
                                       &nat_label_width);

    if (min_width)
        *min_width = min_label_width;
    if (nat_width)
        *nat_width = nat_label_width;

    st_theme_node_adjust_preferred_width (theme_node, min_width, nat_width);
}

static void
applet_calendar_item_get_preferred_height (ClutterActor *actor,
                                           gfloat        for_width,
                                           gfloat       *min_height,
                                           gfloat       *nat_height)
{
    StThemeNode *theme_node = st_widget_get_theme_node ((StWidget *)actor);
    st_theme_node_adjust_for_width (theme_node, &for_width);

    gfloat min_label_height, nat_label_height;
    gfloat min_lunar_height, nat_lunar_height = 0;

    AppletCalendarItem *self = APPLET_CALENDAR_ITEM (actor);
    clutter_actor_get_preferred_height ((ClutterActor *)self->priv->label,
                                        for_width,
                                        &min_label_height,
                                        &nat_label_height);
    if (self->priv->option == OPT_DAY_WITH_LUNAR)
    {
        clutter_actor_get_preferred_height ((ClutterActor *)self->priv->lunar_label,
                                            for_width,
                                            &min_lunar_height,
                                            &nat_lunar_height);
    }

    if (min_height)
        *min_height = min_label_height + min_lunar_height;
    if (nat_height)
        *nat_height = nat_label_height + nat_lunar_height;

    st_theme_node_adjust_preferred_height (theme_node, min_height, nat_height);
}

static void
applet_calendar_item_allocate (ClutterActor *actor,
                               const ClutterActorBox *box,
                               ClutterAllocationFlags flags)
{
    AppletCalendarItem *self = APPLET_CALENDAR_ITEM (actor);

    StThemeNode *theme_node = st_widget_get_theme_node ((StWidget *)actor);

    clutter_actor_set_allocation (actor, box, flags);

    gfloat min_label_width, nat_label_width;
    gfloat min_lunar_width, nat_lunar_width = 0;
    gfloat min_label_height, nat_label_height;
    gfloat min_lunar_height, nat_lunar_height = 0;

    clutter_actor_get_preferred_size ((ClutterActor *)self->priv->label,
                                       &min_label_width,
                                       &min_label_height,
                                       &nat_label_width,
                                       &nat_label_height);
    if (self->priv->option == OPT_DAY_WITH_LUNAR)
    {
        clutter_actor_get_preferred_size ((ClutterActor *)self->priv->lunar_label,
                                          &min_lunar_width,
                                          &min_lunar_height,
                                          &nat_lunar_width,
                                          &nat_lunar_height);
    }

    ClutterActorBox content_box, child_box;
    st_theme_node_get_content_box (theme_node, box, &content_box);

    gfloat avail_width = content_box.x2 - content_box.x1;
    gfloat avail_height = content_box.y2 - content_box.y1;
    gfloat dot_reserve = self->priv->festival_dot ? 4.0f : 0.0f;
    gfloat hh = nat_label_height + nat_lunar_height;

    child_box.x1 = (int)(0.5 + (avail_width - nat_label_width) / 2);
    child_box.x2 = child_box.x1 + nat_label_width;
    child_box.y1 = (int)(0.5 + (avail_height - dot_reserve - hh) / 2);
    child_box.y2 = child_box.y1 + nat_label_height;
    clutter_actor_allocate ((ClutterActor *)self->priv->label, &child_box, flags);

    if (self->priv->option == OPT_DAY_WITH_LUNAR)
    {
        gfloat lunar_width = MIN (nat_lunar_width, avail_width);
        child_box.x1 = content_box.x1 + (int)(0.5 + (avail_width - lunar_width) / 2);
        child_box.x2 = child_box.x1 + lunar_width;
        child_box.y1 = child_box.y2;
        child_box.y2 = MIN (content_box.y2 - dot_reserve, child_box.y1 + nat_lunar_height);
        clutter_actor_allocate ((ClutterActor *)self->priv->lunar_label, &child_box, flags);
    }

    if (self->priv->festival_dot)
    {
        gfloat dot_w = 0, dot_h = 0;
        ClutterActor *dot = CLUTTER_ACTOR (self->priv->festival_dot);
        clutter_actor_get_preferred_size (dot, NULL, NULL, &dot_w, &dot_h);
        if (dot_w <= 0) dot_w = 5.0f;
        if (dot_h <= 0) dot_h = 5.0f;
        child_box.x1 = content_box.x1 + (int)(0.5 + (avail_width - dot_w) / 2);
        child_box.x2 = child_box.x1 + dot_w;
        child_box.y2 = MAX (content_box.y1 + dot_h, content_box.y2 - 2.0f);
        child_box.y1 = child_box.y2 - dot_h;
        clutter_actor_allocate (dot, &child_box, flags);
    }

    if (self->priv->rest_label)
    {
        gfloat badge_width, badge_height;
        ClutterActor *badge = CLUTTER_ACTOR (self->priv->rest_label);
        clutter_actor_get_preferred_size (badge, NULL, NULL, &badge_width, &badge_height);
        child_box.x2 = content_box.x2;
        child_box.x1 = MAX (content_box.x1, child_box.x2 - badge_width);
        child_box.y1 = content_box.y1;
        child_box.y2 = MIN (content_box.y2, child_box.y1 + badge_height);
        clutter_actor_allocate (badge, &child_box, flags);
    }
}

static void
applet_calendar_item_finalize (GObject *calendaritem)
{
    AppletCalendarItemPrivate *priv = APPLET_CALENDAR_ITEM (calendaritem)->priv;
    priv->option = OPT_INVALID;
    priv->data = 0;
    G_OBJECT_CLASS (applet_calendar_item_parent_class)->finalize (calendaritem);
}

static void
applet_calendar_item_class_init (AppletCalendarItemClass *klass)
{
    GObjectClass *objcls = G_OBJECT_CLASS (klass);

    objcls->finalize = applet_calendar_item_finalize;

    ClutterActorClass *actor_class = CLUTTER_ACTOR_CLASS (klass);
    actor_class->get_preferred_width = applet_calendar_item_get_preferred_width;
    actor_class->get_preferred_height = applet_calendar_item_get_preferred_height;
    actor_class->allocate = applet_calendar_item_allocate;
}

static void
applet_calendar_item_init (AppletCalendarItem *self)
{
    AppletCalendarItemPrivate *priv = self->priv = applet_calendar_item_get_instance_private (self);
    priv->option = OPT_INVALID;
    priv->data = -1;

    priv->label = (StLabel *)st_label_new ("");
    _add_actor (self, priv->label);
    clutter_actor_set_reactive ((ClutterActor *)self, TRUE);
    st_widget_set_track_hover ((StWidget *)self, TRUE);
}

StWidget *
applet_calendar_item_new_with_label_month (const gchar *text, int month)
{
    StWidget *item = g_object_new (APPLET_TYPE_CALENDAR_ITEM, NULL);
    AppletCalendarItemPrivate *priv = APPLET_CALENDAR_ITEM (item)->priv;
    priv->option = OPT_MONTH;
    priv->data = month;
    st_label_set_text (priv->label, text);
    return item;
}

StWidget *
applet_calendar_item_new_with_label_year (const gchar *text, int year)
{
    StWidget *item = g_object_new (APPLET_TYPE_CALENDAR_ITEM, NULL);
    AppletCalendarItemPrivate *priv = APPLET_CALENDAR_ITEM (item)->priv;
    priv->option = OPT_YEAR;
    priv->data = year;
    st_label_set_text (priv->label, text);
    return item;
}

StWidget *
applet_calendar_item_new_with_label_day_of_month (const gchar *text, int day_of_month)
{
    StWidget *item = g_object_new (APPLET_TYPE_CALENDAR_ITEM, NULL);
    AppletCalendarItemPrivate *priv = APPLET_CALENDAR_ITEM (item)->priv;
    priv->option = OPT_DAY;
    priv->data = day_of_month;
    st_label_set_text (priv->label, text);
    return item;
}

StWidget *
applet_calendar_item_new_with_label_day_and_lunar (const gchar *text,
                                                   int day_of_month,
                                                   const gchar *lunar)
{
    StWidget *item = g_object_new (APPLET_TYPE_CALENDAR_ITEM, NULL);
    AppletCalendarItemPrivate *priv = APPLET_CALENDAR_ITEM (item)->priv;
    priv->option = OPT_DAY_WITH_LUNAR;
    priv->data = day_of_month;
    st_label_set_text (priv->label, text);
    priv->lunar_label = (StLabel *)st_label_new (lunar);
    st_widget_set_style_class_name ((StWidget *)priv->lunar_label, "calendar-lunar");
    ClutterText *lunar_text = CLUTTER_TEXT (st_label_get_clutter_text (priv->lunar_label));
    clutter_text_set_ellipsize (lunar_text, PANGO_ELLIPSIZE_END);
    clutter_text_set_line_alignment (lunar_text, PANGO_ALIGN_CENTER);
    _add_actor (item, priv->lunar_label);
    return item;
}

CalendarItemOption
applet_calendar_item_get_option (AppletCalendarItem *item)
{
    AppletCalendarItemPrivate *priv = item->priv;
    return priv->option;
}

int
applet_calendar_item_get_item_data (AppletCalendarItem *item)
{
    AppletCalendarItemPrivate *priv = item->priv;
    return priv->data;
}

StWidget *
applet_calendar_item_new_with_label_day_and_lunar_and_rest (const gchar *text,
                                                          int          day_of_month,
                                                          const gchar *lunar,
                                                          int          rest)
{
    StWidget *item = applet_calendar_item_new_with_label_day_and_lunar (text, day_of_month, lunar);
    AppletCalendarItemPrivate *priv = APPLET_CALENDAR_ITEM (item)->priv;
    const gchar *label = rest ? _("R") : _("W");
    const gchar *style = rest ? "calendar-rest-r" : "calendar-rest-w";

    priv->rest_label = ST_LABEL (st_label_new (label));
    st_widget_set_style_class_name (ST_WIDGET (priv->rest_label), style);
    _add_actor (item, priv->rest_label);
    return item;
}

void
applet_calendar_item_set_festival (AppletCalendarItem *item,
                                   const gchar        *festival)
{
    g_return_if_fail (APPLET_IS_CALENDAR_ITEM (item));
    if (festival == NULL || *festival == '\0')
        return;

    AppletCalendarItemPrivate *priv = item->priv;
    if (priv->festival_dot == NULL)
    {
        priv->festival_dot = g_object_new (ST_TYPE_WIDGET,
                                           "style-class", "calendar-festival-dot",
                                           NULL);
        _add_actor (item, priv->festival_dot);
    }
    cdos_tooltip_new (CLUTTER_ACTOR (item), festival);
}
