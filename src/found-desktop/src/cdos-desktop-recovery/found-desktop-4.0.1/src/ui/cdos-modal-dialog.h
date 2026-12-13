#ifndef __MODAL_DIALOG_H__
#define __MODAL_DIALOG_H__

#include "st.h"
#include "cdos-lightbox.h"

typedef enum {
    MODAL_CLOSED,
    MODAL_OPENED,
    MODAL_OPENING,
    MODAL_CLOSING,
    MODAL_FADED_OUT
}ModalState;

#define MAX_KEY_SYM 256

typedef void (*KeyPressAction) (void *userdata, void *modal);

typedef void (*ButtonCallback) (void *button, gint button_event, void *modal);
typedef struct _ModalDialog ModalDialog;
struct _ModalDialog{
    ModalState state;
    gboolean has_modal;
    gboolean cdos_reactive;
    StWidget *group;
    ClutterConstraint *constraint;
    StWidget *background_bin;
    StWidget *dialog_layout;
    CdosLightbox *lightbox;
    ClutterActor *event_blocker;
    StWidget *content_layout;
    StWidget *button_layout;
    GList *buttons;
    StWidget *close_button;
    gboolean hide_close_button;
    ClutterConstraint *close_constraint;

    /* <private> */
    StWidget *initial_key_focus;
    StWidget *saved_key_focus;
    ClutterActor *stack;

    KeyPressAction action_keys[MAX_KEY_SYM];
    void     *action_data[MAX_KEY_SYM];
};

ModalDialog *cdos_modal_dialog_new (gboolean cdos_reactive,
                                    gboolean hide_close_button);
ModalDialog *cdos_modal_dialog_init (ModalDialog *modal,
                                     gboolean cdos_reactive,
                                     const gchar    *style_class);

void cdos_modal_dialog_destroy (ModalDialog *modal);
void cdos_modal_dialog_close (ModalDialog *modal, guint32 timestamp);
gboolean cdos_modal_dialog_open (ModalDialog *modal, guint32 timestamp);

typedef struct _ButtonInfo ButtonInfo;
struct _ButtonInfo {
    char *label;
    KeyPressAction action;
    ButtonCallback callback;
    int   key;
    int   focused;
    void  *userdata;
};

void cdos_modal_dialog_set_buttons (ModalDialog *modal,
                                    GList       *buttons);

gboolean
modal_dialog_pop_modal (ModalDialog *modal_dialog,
                        guint32       timestamp);
gboolean
modal_dialog_push_modal (ModalDialog *modal_dialog,
                         guint32       timestamp);
void
modal_dialog_set_initial_key_focus (ModalDialog *modal_dialog, 
                                    ClutterActor *actor);

#endif // __MODAL_DIALOG_H
