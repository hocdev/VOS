#include "cdos-applet-settings.h"
#include "cdos-extension.h"
#include "cdos-extension-type.h"

#define CDOS_APPLET_SETTINGS_GET_PRIVATE(obj)    \
        (cdos_applet_settings_get_instance_private ((obj)))

G_DEFINE_TYPE_WITH_PRIVATE(CdosAppletSettings, cdos_applet_settings, CDOS_TYPE_PROVIDER);

static void
cdos_applet_settings_class_init(CdosAppletSettingsClass *klass)
{
        /*nothing*/
}

static void
cdos_applet_settings_init(CdosAppletSettings *settings)
{
        /*nothing*/
}
CdosAppletSettings *
cdos_applet_settings_new(GObject *xlet, const gchar *uuid, const gchar *instanceId)
{
    return NULL;
        GObject *obj;       
        obj = g_object_new(CDOS_TYPE_APPLET_SETTINGS, NULL);
        CdosExtensionType *type = cdos_extension_get_extension_type(TYPE_APPLET);
        cdos_provider_set_params(obj, xlet, uuid, instanceId, type, "Applet");
        g_print("debug:%s\n",__func__);
        return obj;
}
gboolean 
cdos_applet_settings_get_is_multi_instance_xlet(CdosAppletSettings *settings,
                                                                                const gchar *uuid)
{
        return cdos_extension_get_max_instances(uuid) > 1;
}

