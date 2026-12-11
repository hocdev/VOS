/* -*- mode: C; c-file-style: "gnu"; indent-tabs-mode: nil; -*- */
/*
 * Copyright (C) 2011 - 2017 Red Hat, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General
 * Public License along with this library; if not, see <http://www.gnu.org/licenses/>.
 *
 * Author: David Zeuthen <davidz@redhat.com>
 */

#include "config.h"

#include <glib/gi18n-lib.h>

#include "cc-online-accounts-panel.h"

struct _CcGoaPanel
{
  CcPanel parent_instance;
};

CC_PANEL_REGISTER (CcGoaPanel, cc_goa_panel)

static void
launch_manager (GtkButton *button)
{
  const gchar *argv[] = { "gnome-online-accounts-gtk", NULL };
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
cc_goa_panel_class_init (CcGoaPanelClass *klass)
{
}

static void
cc_goa_panel_init (CcGoaPanel *self)
{
  GtkWidget *button = gtk_button_new_with_label (_("Manage Online Accounts"));

  gtk_widget_set_halign (button, GTK_ALIGN_CENTER);
  gtk_widget_set_valign (button, GTK_ALIGN_CENTER);
  gtk_container_add (GTK_CONTAINER (self), button);
  g_signal_connect (button, "clicked", G_CALLBACK (launch_manager), NULL);
  gtk_widget_show (button);
}
