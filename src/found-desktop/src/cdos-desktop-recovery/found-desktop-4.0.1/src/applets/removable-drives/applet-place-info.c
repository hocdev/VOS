#include "applet-place-info.h"

 
struct _CdosPlaceInfoPrivate
{
        gchar       *id;
        gchar       *name;
        gchar       *lowerName;
        gpointer     iconFactory;
        gpointer     launch;
};

G_DEFINE_TYPE_WITH_PRIVATE(CdosPlaceInfo, cdos_place_info, G_TYPE_OBJECT);

#define CDOS_PLACE_INFO_GET_PRIVATE(obj)    \
        (cdos_place_info_get_instance_private ((obj)))

static void 
cdos_place_info_init(CdosPlaceInfo *info);

static void
cdos_place_info_class_init(CdosPlaceInfoClass *klass);

static void 
cdos_place_info_finalize(GObject *gobject);

static gint 
index_of(const gchar *haystack, const gchar *needle);

static void 
cdos_place_info_init(CdosPlaceInfo *info)
{
        info->priv = CDOS_PLACE_INFO_GET_PRIVATE(info);

        info->priv->id = NULL;
        info->priv->name = NULL;
        info->priv->lowerName = NULL;
        info->priv->iconFactory = NULL;
        info->priv->launch = NULL;
}

static void
cdos_place_info_class_init(CdosPlaceInfoClass *klass)
{
        GObjectClass *gobject_class = G_OBJECT_CLASS(klass);
        GParamSpec *psec;

        gobject_class->finalize = cdos_place_info_finalize;
}

static void 
cdos_place_info_finalize(GObject *gobject)
{
        CdosPlaceInfoPrivate *priv = CDOS_PLACE_INFO(gobject)->priv;

        if (priv->id) {
                g_free(priv->id);
        }

        if (priv->name) {
                g_free(priv->name);
        }

        if (priv->lowerName) {
                g_free(priv->lowerName);
        }

        G_OBJECT_CLASS(cdos_place_info_parent_class)->finalize(gobject);
}

CdosPlaceInfo *
cdos_place_info_new_with_params(gchar   *id, 
                                gchar   *name, 
                                gpointer iconFactory,
                                gpointer launch)
{
        GObject *gobject;
        gobject = g_object_new(CDOS_TYPE_PLACE_INFO, NULL);
        cdos_place_info_set_params(CDOS_PLACE_INFO(gobject), id, name, iconFactory, launch);
        return CDOS_PLACE_INFO(gobject);
}

CdosPlaceInfo *
cdos_place_info_set_params(CdosPlaceInfo *info,
                           gchar *id,
                           gchar *name,
                           gpointer iconFactory,
                           gpointer launch)
{
        CdosPlaceInfoPrivate *priv = info->priv;
        if (priv->id)
        {
            g_free(priv->id);
        }
        priv->id = g_strdup(id);

        if (priv->name)
        {
            g_free(priv->name);
        }
        priv->name = g_strdup(name);

        if (priv->lowerName) 
        {
            g_free(priv->lowerName);
        }
        priv->lowerName = g_utf8_strdown(priv->name, -1);

        priv->iconFactory = iconFactory;   
        priv->launch = launch;

        return info;
}

MATCHTYPE 
cdos_place_info_match_terms(CdosPlaceInfo *info, GArray *terms)
{
        MATCHTYPE mtype = NONE;
        int i;
        gchar *term;
        gint idx;
        for (i = 0; i < terms->len; i++) {
                term = g_array_index(terms, gchar *, i);
                idx = index_of(info->priv->lowerName, term);

                if (idx == 0) {
                        mtype = PREFIX;
                } else if (idx > 0) {
                        if (mtype == NONE)
                                mtype = MULTIPLE_SUBSTRING;
                } else {
                        mtype = NONE;
                        return mtype;
                }
        }
        return mtype;
}

static gint 
index_of(const gchar *haystack, const gchar *needle)
{
        if (haystack == NULL || needle == NULL)
                return -1;

        gchar *m = g_strrstr(haystack, needle);
        if(m){
                return m-haystack+1;
        }

        return -1;
}

gboolean 
cdos_place_info_is_removeable(CdosPlaceInfo *info)
{
        return FALSE;
}

GAppLaunchContext *
cdos_place_info_make_launch_conext(CdosPlaceInfoParams *params)
{
        GdkAppLaunchContext *launch = NULL;

/*       launch = (GdkAppLaunchContext *)cdos_global_create_app_launch_context(cdos_global_get());

        if (params->workspace != -1) 
               gdk_app_launch_context_set_desktop(launch, params->workspace);
       if (params->timestamp != 0)
               gdk_app_launch_context_set_timestamp(launch, params->timestamp);*/

        return launch;
}

gchar *
cdos_place_info_get_id(CdosPlaceInfo *info)
{
        return info->priv->id;
}

gchar *
cdos_place_info_get_name(CdosPlaceInfo *info)
{
        return info->priv->name;
}

CdosPlaceInfo *
cdos_place_info_new(void)
{
    return CDOS_PLACE_INFO(g_object_new(CDOS_TYPE_PLACE_INFO, NULL));
}
