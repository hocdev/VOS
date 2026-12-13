#ifndef __CDOS_APPSWITCHER_H__
#define __CDOS_APPSWITCHER_H__

#include "cdos-types.h"

#include <meta/keybindings.h>

typedef struct _AppSwitcher AppSwitcher;

typedef int (*FilterFunc) (void *data);

typedef int (*FilterFunc_p) (void *data, const void *ptr);

GList *g_list_filter (const GList *list, FilterFunc filter_func);

GList *g_list_filter_p (const GList *list, FilterFunc_p filter_func, const void *data);

GList *cdos_get_windows_for_binding (MetaKeyBinding *binding);

gboolean appswitcher_is_running (void);
gboolean cdos_appswitcher_get_enable (void);
void cdos_appswitcher_set_enable (gboolean enabled);

#endif // __UI_APPSWITCHER_H__
