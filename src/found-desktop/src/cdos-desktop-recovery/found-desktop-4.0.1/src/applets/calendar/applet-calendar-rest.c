/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "applet-calendar-rest.h"

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <json-glib/json-glib.h>
#include <string.h>

#define NAGER_HOLIDAY_API_URL "https://date.nager.at/api/v3/PublicHolidays/%d/%s"

enum
{
    SIGNAL_HOLIDAYS_UPDATED,
    LAST_SIGNAL
};

static guint signals[LAST_SIGNAL] = { 0 };

typedef struct
{
    GHashTable *years;
    GHashTable *holidays;
    GHashTable *fetched_years;
    gchar *country_code;
    gboolean prefer_local_name;
} AppletCalendarRestPrivate;

struct _AppletCalendarRest
{
    GObject parent;
    AppletCalendarRestPrivate *priv;
};

typedef struct
{
    AppletCalendarRest *rest;
    gint year;
    gchar *tmp_path;
    gchar *cache_path;
} HolidayFetchContext;

G_DEFINE_TYPE_WITH_PRIVATE (AppletCalendarRest, applet_calendar_rest, G_TYPE_OBJECT)

static void
holiday_fetch_context_free (HolidayFetchContext *ctx)
{
    g_clear_object (&ctx->rest);
    g_free (ctx->tmp_path);
    g_free (ctx->cache_path);
    g_free (ctx);
}

static void
detect_locale_country (gchar **out_country, gboolean *out_prefer_local)
{
    const gchar *loc = g_getenv ("LC_ALL");
    if (!loc || !*loc)
        loc = g_getenv ("LC_TIME");
    if (!loc || !*loc)
        loc = g_getenv ("LANG");

    *out_prefer_local = (loc != NULL && g_str_has_prefix (loc, "vi"));
    if (loc != NULL)
    {
        const gchar *us = strchr (loc, '_');
        if (us != NULL && g_ascii_isupper (us[1]) && g_ascii_isupper (us[2]))
        {
            *out_country = g_strndup (us + 1, 2);
            return;
        }
    }
    *out_country = g_strdup ("VN");
}

static void
applet_calendar_rest_finalize (GObject *object)
{
    AppletCalendarRest *self = APPLET_CALENDAR_REST (object);
    g_hash_table_unref (self->priv->years);
    g_hash_table_unref (self->priv->holidays);
    g_hash_table_unref (self->priv->fetched_years);
    g_free (self->priv->country_code);
    G_OBJECT_CLASS (applet_calendar_rest_parent_class)->finalize (object);
}

static void
applet_calendar_rest_class_init (AppletCalendarRestClass *klass)
{
    G_OBJECT_CLASS (klass)->finalize = applet_calendar_rest_finalize;

    signals[SIGNAL_HOLIDAYS_UPDATED] = g_signal_new (
        "holidays-updated",
        G_TYPE_FROM_CLASS (klass),
        G_SIGNAL_RUN_LAST,
        0,
        NULL, NULL, NULL,
        G_TYPE_NONE, 0);
}

static void
applet_calendar_rest_init (AppletCalendarRest *self)
{
    self->priv = applet_calendar_rest_get_instance_private (self);
    self->priv->years = g_hash_table_new_full (g_direct_hash, g_direct_equal, NULL,
                                               (GDestroyNotify) json_object_unref);
    self->priv->holidays = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_free);
    self->priv->fetched_years = g_hash_table_new (g_direct_hash, g_direct_equal);
    detect_locale_country (&self->priv->country_code, &self->priv->prefer_local_name);
}

static gboolean
parse_nager_holidays_file (AppletCalendarRest *self, const gchar *path)
{
    g_autoptr(JsonParser) parser = json_parser_new ();
    if (!json_parser_load_from_file (parser, path, NULL))
        return FALSE;

    JsonNode *root = json_parser_get_root (parser);
    if (!root || !JSON_NODE_HOLDS_ARRAY (root))
        return FALSE;

    JsonArray *arr = json_node_get_array (root);
    guint len = json_array_get_length (arr);
    gboolean added = FALSE;

    for (guint i = 0; i < len; i++)
    {
        JsonNode *elem = json_array_get_element (arr, i);
        if (!elem || !JSON_NODE_HOLDS_OBJECT (elem))
            continue;
        JsonObject *obj = json_node_get_object (elem);
        const gchar *date_str = json_object_get_string_member_with_default (obj, "date", NULL);
        const gchar *local_name = json_object_get_string_member_with_default (obj, "localName", NULL);
        const gchar *en_name = json_object_get_string_member_with_default (obj, "name", NULL);
        const gchar *label = self->priv->prefer_local_name
            ? (local_name && *local_name ? local_name : en_name)
            : (en_name && *en_name ? en_name : local_name);

        if (date_str && *date_str && label && *label)
        {
            g_hash_table_replace (self->priv->holidays, g_strdup (date_str), g_strdup (label));
            added = TRUE;
        }
    }
    return added;
}

static void
on_holiday_fetch_done (GObject *source, GAsyncResult *res, gpointer user_data)
{
    HolidayFetchContext *ctx = user_data;
    g_autoptr(GError) error = NULL;

    if (g_subprocess_wait_check_finish (G_SUBPROCESS (source), res, &error))
    {
        if (g_rename (ctx->tmp_path, ctx->cache_path) == 0 &&
            parse_nager_holidays_file (ctx->rest, ctx->cache_path))
        {
            g_signal_emit (ctx->rest, signals[SIGNAL_HOLIDAYS_UPDATED], 0);
        }
        else
        {
            g_unlink (ctx->tmp_path);
        }
    }
    else
    {
        g_unlink (ctx->tmp_path);
    }

    holiday_fetch_context_free (ctx);
}

static void
ensure_online_holidays (AppletCalendarRest *self, gint year)
{
    gpointer key = GINT_TO_POINTER (year);
    if (g_hash_table_contains (self->priv->fetched_years, key))
        return;

    g_hash_table_add (self->priv->fetched_years, key);

    g_autofree gchar *cache_dir = g_build_filename (g_get_user_cache_dir (), "vos-calendar", NULL);
    g_mkdir_with_parents (cache_dir, 0755);

    g_autofree gchar *filename = g_strdup_printf ("holidays_%s_%d.json", self->priv->country_code, year);
    g_autofree gchar *cache_path = g_build_filename (cache_dir, filename, NULL);

    if (g_file_test (cache_path, G_FILE_TEST_IS_REGULAR) &&
        parse_nager_holidays_file (self, cache_path))
    {
        return;
    }

    g_autofree gchar *url = g_strdup_printf (NAGER_HOLIDAY_API_URL, year, self->priv->country_code);
    g_autofree gchar *tmp_path = g_strdup_printf ("%s.tmp", cache_path);

    g_autoptr(GError) error = NULL;
    g_autoptr(GSubprocess) proc = g_subprocess_new (
        G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_SILENCE,
        &error,
        "curl", "-fsSL", "--max-time", "8", "-o", tmp_path, url,
        NULL);
    if (!proc)
        return;

    HolidayFetchContext *ctx = g_new0 (HolidayFetchContext, 1);
    ctx->rest = g_object_ref (self);
    ctx->year = year;
    ctx->tmp_path = g_steal_pointer (&tmp_path);
    ctx->cache_path = g_steal_pointer (&cache_path);

    g_subprocess_wait_check_async (proc, NULL, on_holiday_fetch_done, ctx);
}

static JsonObject *
lookup_year (AppletCalendarRest *self, gint year)
{
    gpointer key = GINT_TO_POINTER (year);
    JsonObject *object = g_hash_table_lookup (self->priv->years, key);

    if (object)
        return object;

    g_autofree gchar *filename =
        g_strdup_printf (CDOS_DATADIR "/data/holiday/data_%d.json", year);
    g_autoptr(JsonParser) parser = json_parser_new ();

    if (!json_parser_load_from_file (parser, filename, NULL))
        return NULL;

    JsonNode *root = json_parser_get_root (parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT (root))
        return NULL;

    object = json_node_dup_object (root);
    g_hash_table_insert (self->priv->years, key, object);
    return object;
}

const gchar *
applet_calendar_rest_get_holiday_name (AppletCalendarRest *self, GDateTime *date)
{
    g_return_val_if_fail (APPLET_IS_CALENDAR_REST (self), NULL);
    g_return_val_if_fail (date != NULL, NULL);

    gint year = g_date_time_get_year (date);
    ensure_online_holidays (self, year);

    gchar date_key[16];
    g_snprintf (date_key, sizeof date_key, "%04d-%02d-%02d",
                year, g_date_time_get_month (date), g_date_time_get_day_of_month (date));
    return g_hash_table_lookup (self->priv->holidays, date_key);
}

gint
applet_calendar_rest_is_rest_day (AppletCalendarRest *self, GDateTime *date)
{
    g_return_val_if_fail (APPLET_IS_CALENDAR_REST (self), -1);
    g_return_val_if_fail (date != NULL, -1);

    JsonObject *year = lookup_year (self, g_date_time_get_year (date));
    if (year)
    {
        gchar month[3], day[3];
        g_snprintf (month, sizeof month, "%d", g_date_time_get_month (date));
        g_snprintf (day, sizeof day, "%d", g_date_time_get_day_of_month (date));

        JsonNode *month_node = json_object_get_member (year, month);
        if (month_node && JSON_NODE_HOLDS_OBJECT (month_node))
        {
            JsonNode *day_node = json_object_get_member (json_node_get_object (month_node), day);
            if (day_node && JSON_NODE_HOLDS_VALUE (day_node) &&
                json_node_get_value_type (day_node) == G_TYPE_INT64)
            {
                gint64 value = json_node_get_int (day_node);
                if (value >= G_MININT && value <= G_MAXINT)
                    return (gint) value;
            }
        }
    }

    if (applet_calendar_rest_get_holiday_name (self, date) != NULL)
        return 1;

    return -1;
}
