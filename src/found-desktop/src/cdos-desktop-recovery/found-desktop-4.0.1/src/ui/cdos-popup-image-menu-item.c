#include "cdos-popup-image-menu-item.h"

struct  _CdosPopupImageMenuItemPrivate
{
	StLabel  *label;
	StIcon   *icon;
};

G_DEFINE_TYPE_WITH_PRIVATE (CdosPopupImageMenuItem, cdos_popup_image_menu_item, CDOS_TYPE_POPUP_BASE_MENU_ITEM);

static void
cdos_popup_image_menu_item_init(CdosPopupImageMenuItem *item)
{
	item->priv = cdos_popup_image_menu_item_get_instance_private (item);
	item->priv->label = (StLabel *)st_label_new(NULL);
	//st_widget_set_style_class_name(item->priv->label,"popup-menu-item-label");
	item->priv->icon = (StIcon *)g_object_new (ST_TYPE_ICON,
                                               "style-class", "popup-menu-item-icon",
                                               NULL);
	ActorChild params;
	params.expand = FALSE;
	params.align = CLUTTER_ACTOR_ALIGN_START;
	cdos_popup_base_menu_item_add_actor(CDOS_POPUP_BASE_MENU_ITEM(item), CLUTTER_ACTOR(item->priv->icon), &params);
	params.expand = TRUE;
	cdos_popup_base_menu_item_add_actor(CDOS_POPUP_BASE_MENU_ITEM(item), CLUTTER_ACTOR(item->priv->label), &params);
}

static void
cdos_popup_image_menu_item_class_init(CdosPopupImageMenuItemClass *klass)
{
}

CdosPopupImageMenuItem *
cdos_popup_image_menu_item_new (void)
{
	return g_object_new (CDOS_TYPE_POPUP_IMAGE_MENU_ITEM, NULL);
}

CdosPopupImageMenuItem *
cdos_popup_image_menu_item_new_with_params (const gchar *icon_name,const gchar *text)
{
	CdosPopupImageMenuItem 		*gobject;
	gobject = g_object_new(CDOS_TYPE_POPUP_IMAGE_MENU_ITEM, NULL);
	cdos_popup_image_menu_item_set_label(gobject, text);
	cdos_popup_image_menu_item_set_icon_by_gicon(gobject, icon_name);
	return gobject;
}

void
cdos_popup_image_menu_item_set_icon(CdosPopupImageMenuItem *item, const gchar *icon_name)
{
	g_return_if_fail (CDOS_IS_POPUP_IMAGE_MENU_ITEM (item));
	CdosPopupImageMenuItemPrivate *priv = item->priv;
	st_icon_set_icon_name (priv->icon, icon_name);
}

void
cdos_popup_image_menu_item_set_label (CdosPopupImageMenuItem *item,
				                      const gchar            *text)
{
	CdosPopupImageMenuItemPrivate 		       *priv;
	g_return_if_fail(CDOS_IS_POPUP_IMAGE_MENU_ITEM(item));
	priv = item->priv;
	if (priv->label) {
		st_label_set_text(priv->label, text);
	}
}
void
cdos_popup_image_menu_item_set_icon_by_gicon(CdosPopupImageMenuItem *item, const gchar *icon_name){
	g_return_if_fail(CDOS_IS_POPUP_IMAGE_MENU_ITEM(item));
	if(icon_name == NULL){
		return;
	}
	CdosPopupImageMenuItemPrivate *priv = item->priv;
	GError *error = NULL;
	GIcon *gicon = g_icon_new_for_string (icon_name, &error);
	if(error){
		g_warning ("%s", error->message);
		g_error_free(error);
		return ;
	}
	if (gicon){
		st_icon_set_gicon (priv->icon, gicon);
		g_object_unref (gicon);
	}
}
