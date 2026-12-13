#include "applet-place-device-info.h"
#include <gio/gio.h>

struct _CdosPlaceDeviceInfoPrivate
{
        GMount *mount;
};

G_DEFINE_TYPE_WITH_PRIVATE(CdosPlaceDeviceInfo, cdos_place_device_info, CDOS_TYPE_PLACE_INFO);

#define CDOS_PLACE_DEVICE_INFO_GET_PRIVATE(obj)    \
        (cdos_place_device_info_get_instance_private ((obj)))

static void
cdos_place_device_info_remove_finish(GObject *object,
                                     GAsyncResult *res,
                                     gpointer info);

static void 
cdos_place_device_info_finalize(GObject *gobject);

static void
cdos_place_device_info_class_init(CdosPlaceDeviceInfoClass *klass);

static void 
cdos_place_device_info_init(CdosPlaceDeviceInfo *info);

static void 
cdos_place_device_info_init(CdosPlaceDeviceInfo *info)
{
        info->priv = CDOS_PLACE_DEVICE_INFO_GET_PRIVATE(info);
        info->priv->mount = NULL;
}

static void
cdos_place_device_info_class_init(CdosPlaceDeviceInfoClass *klass)
{
        GObjectClass *gobject_class = G_OBJECT_CLASS(klass);

        gobject_class->finalize = cdos_place_device_info_finalize;
}

static void 
cdos_place_device_info_finalize(GObject *gobject)
{
        CdosPlaceDeviceInfoPrivate *priv = CDOS_PLACE_DEVICE_INFO(gobject)->priv;

        if (priv->mount)
        {
            g_object_unref(priv->mount);
        }
        
        G_OBJECT_CLASS(cdos_place_device_info_parent_class)->finalize(gobject);    
}

CdosPlaceDeviceInfo *
cdos_place_device_info_new_with_params(GMount *mount)
{
        GObject *gobject;
        gobject = g_object_new(CDOS_TYPE_PLACE_DEVICE_INFO, NULL);
        cdos_place_device_info_set_params(CDOS_PLACE_DEVICE_INFO(gobject), mount);

        return gobject;
}

CdosPlaceDeviceInfo *
cdos_place_device_info_set_params(CdosPlaceDeviceInfo *info,
                                  GMount *mount)
{
        CdosPlaceDeviceInfoPrivate *priv = info->priv;
        if (priv->mount) 
        {
            g_object_unref(priv->mount);
        }

        priv->mount = mount;
        g_object_ref(priv->mount);

        gchar *name = g_mount_get_name(mount);
        GFile *file  = g_mount_get_root(mount);
        gchar *uri = g_file_get_uri(file);
        gchar *id = g_strconcat("mount:", uri, NULL);      
        cdos_place_info_set_params(info, id, name, NULL, FALSE);

        g_free(name);
        g_object_unref(file);
        g_free(uri);
        g_free(id);

        return info;
}

ClutterActor *
cdos_place_device_info_icon_factory(CdosPlaceDeviceInfo *info,
                                    gint size)
{
        GIcon *icon = g_mount_get_icon(info->priv->mount);
        StTextureCache *cache = st_texture_cache_get_default();
        return  st_texture_cache_load_gicon(cache, NULL, icon, size);
}

void
cdos_place_device_info_launch(CdosPlaceDeviceInfo *info,
                              CdosPlaceInfoParams *params)
{
        gchar *uri = g_file_get_uri(g_mount_get_root(info->priv->mount));
        GAppLaunchContext *context = cdos_place_info_make_launch_conext(params);
        g_app_info_launch_default_for_uri(uri, context, NULL);
}

gboolean 
cdos_place_device_info_is_removable(CdosPlaceDeviceInfo *info)
{
        if (NULL == info)
            return FALSE;

        return g_mount_can_unmount(info->priv->mount);
}

void
cdos_place_device_info_remove(CdosPlaceDeviceInfo *info)
{
        CdosPlaceDeviceInfoPrivate *priv = info->priv;
        if(!cdos_place_device_info_is_removable(info)) 
                return;

        if (g_mount_can_eject(priv->mount)) 
                g_mount_eject(priv->mount, G_MOUNT_UNMOUNT_NONE, NULL, 
                                cdos_place_device_info_remove_finish, info);
        else 
                g_mount_unmount(priv->mount, G_MOUNT_UNMOUNT_NONE, NULL, 
                                cdos_place_device_info_remove_finish, info);
}

static void
cdos_place_device_info_remove_finish(GObject *object,
                                     GAsyncResult *res,
                                     gpointer info)
{
        CdosPlaceDeviceInfoPrivate *priv=CDOS_PLACE_DEVICE_INFO(info)->priv;
        
        if (g_mount_can_eject(priv->mount)) {
            g_mount_eject_finish(priv->mount, res, NULL);
        } else {
            g_mount_unmount_finish(priv->mount, res, NULL);
        }
}

