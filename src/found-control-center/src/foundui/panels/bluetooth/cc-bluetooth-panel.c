/*
 *
 *  Copyright (C) 2013  Bastien Nocera <hadess@hadess.net>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 */

#include "config.h"

#include <glib/gi18n-lib.h>

#include "cc-bluetooth-panel.h"

struct _CcBluetoothPanel
{
  CcPanel parent_instance;
};

CC_PANEL_REGISTER (CcBluetoothPanel, cc_bluetooth_panel)

static void
launch_manager (GtkButton *button)
{
  const gchar *argv[] = { "blueman-manager", NULL };
  g_autoptr(GError) error = NULL;
  g_autoptr(GSubprocess) process = NULL;

  process = g_subprocess_newv (argv, G_SUBPROCESS_FLAGS_NONE, &error);
  if (process == NULL)
    {
      GtkWidget *dialog;
      GtkWidget *window = gtk_widget_get_toplevel (GTK_WIDGET (button));

      dialog = gtk_message_dialog_new (GTK_IS_WINDOW (window) ? GTK_WINDOW (window) : NULL,
                                       GTK_DIALOG_DESTROY_WITH_PARENT,
                                       GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                       "%s", error->message);
      g_signal_connect (dialog, "response", G_CALLBACK (gtk_widget_destroy), NULL);
      gtk_widget_show (dialog);
    }
}

static void
cc_bluetooth_panel_class_init (CcBluetoothPanelClass *klass)
{
}

static void
cc_bluetooth_panel_init (CcBluetoothPanel *self)
{
  GtkWidget *button = gtk_button_new_with_label (_("Open Bluetooth Manager"));

  gtk_widget_set_halign (button, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_container_add (GTK_CONTAINER (self), button);
  g_signal_connect (button, "clicked", G_CALLBACK (launch_manager), NULL);
  gtk_widget_show (button);
}
