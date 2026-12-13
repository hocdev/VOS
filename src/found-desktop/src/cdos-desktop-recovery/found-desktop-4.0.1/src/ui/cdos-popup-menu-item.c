#include "cdos-popup-menu-item.h"
#include "st.h"

struct _CdosPopupMenuItemPrivate
{
    StLabel  *label;
};

G_DEFINE_TYPE_WITH_PRIVATE (CdosPopupMenuItem, cdos_popup_menu_item, CDOS_TYPE_POPUP_BASE_MENU_ITEM);

static void
cdos_popup_menu_item_class_init (CdosPopupMenuItemClass *klass)
{
}

static void
cdos_popup_menu_item_init (CdosPopupMenuItem *item)
{
    CdosPopupMenuItemPrivate *priv;
    priv = item->priv = cdos_popup_menu_item_get_instance_private (item);
    priv->label = ST_LABEL (st_label_new (""));
    ActorChild actor;
    actor.align = CLUTTER_ACTOR_ALIGN_START;
    actor.expand = TRUE;
    cdos_popup_base_menu_item_add_actor ((CdosPopupBaseMenuItem *)item, (ClutterActor *)priv->label, &actor);
}

CdosPopupMenuItem *
cdos_popup_menu_item_new (void)
{
    return g_object_new (CDOS_TYPE_POPUP_MENU_ITEM, NULL);
}

CdosPopupMenuItem *
cdos_popup_menu_item_new_with_params (const gchar *text,
                                      PopupBaseMenuItemInit *params)
{
    CdosPopupMenuItem *gobject;

    gobject = g_object_new(CDOS_TYPE_POPUP_MENU_ITEM, NULL);

    cdos_popup_base_menu_item_set_params((CdosPopupBaseMenuItem *)gobject, params);

    cdos_popup_menu_item_set_label(gobject, text);

    return gobject;
}

void
cdos_popup_menu_item_set_label(CdosPopupMenuItem *item, const gchar *label)
{
    CdosPopupMenuItemPrivate *priv;
    g_return_if_fail (CDOS_IS_POPUP_MENU_ITEM (item));

    priv = item->priv;

    if (priv->label)
    {
        st_label_set_text (priv->label, label);
    }
}

StLabel *
cdos_popup_menu_item_get_label(CdosPopupMenuItem *item)
{
    CdosPopupMenuItemPrivate *priv;
    g_return_val_if_fail(CDOS_IS_POPUP_MENU_ITEM(item), NULL);

    priv = item->priv;
    return priv->label;
}

void
cdos_popup_menu_item_set_label_align(CdosPopupMenuItem *item, StAlign align, guint margin)
{
    CdosPopupMenuItemPrivate *priv;
    g_return_if_fail(CDOS_IS_POPUP_MENU_ITEM(item));
    priv = item->priv;
    if(align == ST_ALIGN_END)
    {
        clutter_actor_set_margin_right(CLUTTER_ACTOR(priv->label), margin);
    }
    else if(align == ST_ALIGN_START)
    {
        clutter_actor_set_margin_left (CLUTTER_ACTOR(priv->label), margin);
    }
    if (align == ST_ALIGN_MIDDLE)
        g_object_set (priv->label, "x-expand", TRUE, "x-align", CLUTTER_ACTOR_ALIGN_CENTER, NULL);
    else if (align == ST_ALIGN_START)
        g_object_set (priv->label, "x-align", CLUTTER_ACTOR_ALIGN_START, NULL);
    else if (align == ST_ALIGN_END)
        g_object_set (priv->label, "x-align", CLUTTER_ACTOR_ALIGN_END, NULL);
}
