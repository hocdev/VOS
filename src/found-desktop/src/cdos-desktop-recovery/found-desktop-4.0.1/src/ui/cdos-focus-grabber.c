
#include "cdos-focus-grabber.h"
#include "cdos-source.h"
#include "cdos-global.h"
#include "cdos-layout-manager.h"
#include "cdos-overview.h"

/* FocusGrabber start: */
G_DEFINE_TYPE (CdosFocusGrabber, cdos_focus_grabber, G_TYPE_OBJECT);

/* signal */
enum
{
    FOCUS_GRABBED, // focus-grabbed
    BUTTON_PRESSED, // button-pressed
    ESCAPE_PRESSED, // escape-pressed
    FOCUS_UNGRABBED, // focus-ungrabbed
    LAST_SIGNAL
};

static guint cdos_focus_grabber_signals[LAST_SIGNAL] = {0};

/* Public Value */
// CdosGlobal *global;
MetaDisplay *display;
ClutterStage *global_stage;

/* declare */
static gboolean onCapturedEvent_cb (GObject *obj, ClutterEvent *event, gpointer user_data);

// Because we grab focus differently in the overview
// and in the main view, we need to change how it is
// done when we move between the two.

static void
toggleFocusGrabMode (GObject *gobject, gpointer user_data)
{
    CdosFocusGrabber *self = CDOS_FOCUS_GRABBER (user_data);

    if (self->hasFocus)
    {
        self->togglingFocusGrabMode = TRUE;
        cdos_focus_grabber_ungrab_focus (self);
        cdos_focus_grabber_grab_focus (self, self->actor);
        self->togglingFocusGrabMode = FALSE;
    }
}

/* ========== GObject ========== */
static void
cdos_focus_grabber_finalize (GObject *gobject)
{
    CdosFocusGrabber *self = CDOS_FOCUS_GRABBER (gobject);

    g_free (self->actor);
    g_free (self->prevFocusedWindow);
    g_free (self->prevKeyFocusActor);

    G_OBJECT_CLASS (cdos_focus_grabber_parent_class)->finalize (gobject);
}

static void
cdos_focus_grabber_class_init (CdosFocusGrabberClass *klass)
{
    GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

    cdos_focus_grabber_signals[FOCUS_GRABBED] = g_signal_new ("focus-grabbed",
                                                              G_TYPE_FROM_CLASS (klass),
                                                              G_SIGNAL_RUN_LAST,
                                                              0,
                                                              NULL,
                                                              NULL,
                                                              g_cclosure_marshal_VOID__VOID,
                                                              G_TYPE_NONE,
                                                              0);

    cdos_focus_grabber_signals[BUTTON_PRESSED] = g_signal_new ("button-pressed",
                                                               G_TYPE_FROM_CLASS (klass),
                                                               G_SIGNAL_RUN_LAST,
                                                               0,
                                                               NULL,
                                                               NULL,
                                                               g_cclosure_marshal_VOID__OBJECT,
                                                               G_TYPE_NONE,
                                                               1,
                                                               G_TYPE_OBJECT);

    cdos_focus_grabber_signals[ESCAPE_PRESSED] = g_signal_new ("escape-pressed",
                                                               G_TYPE_FROM_CLASS (klass),
                                                               G_SIGNAL_RUN_LAST,
                                                               0,
                                                               NULL,
                                                               NULL,
                                                               g_cclosure_marshal_VOID__VOID,
                                                               G_TYPE_NONE,
                                                               0);

    cdos_focus_grabber_signals[FOCUS_UNGRABBED] = g_signal_new ("focus-ungrabbed",
                                                                G_TYPE_FROM_CLASS (klass),
                                                                G_SIGNAL_RUN_LAST,
                                                                0,
                                                                NULL,
                                                                NULL,
                                                                g_cclosure_marshal_VOID__VOID,
                                                                G_TYPE_NONE,
                                                                0);

    gobject_class->finalize = cdos_focus_grabber_finalize;
}

static void
cdos_focus_grabber_init (CdosFocusGrabber *self)
{
    self->actor = NULL;

    self->hasFocus = FALSE;
    self->prevFocusedWindow = NULL;
    self->prevKeyFocusActor = NULL;

    self->focusActorChangedId = 0;
    self->stageInputModeChangedId = 0;
    self->capturedEventId = 0;
    self->togglingFocusGrabMode = FALSE;

    CdosOverview *overview = cdos_overview_get ();
    // CdosExpo *expo = cdos_monkey_plugin_get_expo ();

    //"hidden" or "showing"
    g_signal_connect (overview, "showing", G_CALLBACK (toggleFocusGrabMode), self);
    g_signal_connect (overview, "hidden", G_CALLBACK (toggleFocusGrabMode), self);
    // g_signal_connect (expo, "expo-showing", G_CALLBACK (toggleFocusGrabMode), self);
    // g_signal_connect (expo, "expo-hidden", G_CALLBACK (toggleFocusGrabMode), self);
}

CdosFocusGrabber *
cdos_focus_grabber_new (void)
{
    CdosFocusGrabber *self = g_object_new (CDOS_TYPE_FOCUS_GRABBER, NULL);
    return self;
}

/* ======== GObject END ========== */
static gboolean
onCapturedEvent_cb (GObject *obj, ClutterEvent *event, gpointer user_data)
{
    CdosFocusGrabber *self = CDOS_FOCUS_GRABBER (user_data);
    ClutterActor *source = clutter_event_get_source (event);
    guint symbol;
    CdosLayoutManager *layout_manager = NULL;

    switch (event->type)
    {
        case CLUTTER_BUTTON_PRESS: // Clutter.EventType.BUTTON_PRESS:
            layout_manager = cdos_layout_manager_get_default ();
            gboolean tmp =
                clutter_actor_contains (CLUTTER_ACTOR (cdos_layout_manager_get_keyboardbox (layout_manager)), source);
            if (!clutter_actor_contains (self->actor, source) && !tmp)
            {
                g_signal_emit_by_name (self, "button-pressed", source);
            }

            break;

        case CLUTTER_KEY_PRESS: // Clutter.EventType.KEY_PRESS:

            symbol = clutter_event_get_key_symbol (event);

            if (symbol == CLUTTER_KEY_Escape)
            {
                g_debug (" ----- LINE: %d FILE:%s Escape Key Press", __LINE__, __FILE__);
                g_signal_emit_by_name (self, "escape-pressed");

                return TRUE;
            }

            break;

        default:
            g_debug ("LINE:%d FUNCTION:%s event->type error!", __LINE__, __FUNCTION__);
    }

    return FALSE;
}

static void
stageInputModeChanged_cb (GObject *gobject, GParamSpec *pspec, gpointer user_data)
{
    CdosFocusGrabber *self = CDOS_FOCUS_GRABBER (user_data);
    cdos_focus_grabber_ungrab_focus (self);
}

static void
focusActorChanged_cb (ClutterStage *stage, GParamSpec *pspec, gpointer user_data)
{
    CdosFocusGrabber *self = CDOS_FOCUS_GRABBER (user_data);
    ClutterActor *focusedActor = clutter_stage_get_key_focus (stage);

    if (!focusedActor || !clutter_actor_contains (self->actor, focusedActor))
    {
        self->prevKeyFocusActor = NULL;
        cdos_focus_grabber_ungrab_focus (self);
    }
}

void
cdos_focus_grabber_grab_focus (CdosFocusGrabber *self, ClutterActor *actor)
{
    g_return_if_fail (CDOS_IS_FOCUS_GRABBER (self));
    if (self->hasFocus)
    {
        return;
    }

    CdosGlobal *global = cdos_global_get ();
    display = cdos_global_get_display (global);
    global_stage = cdos_global_get_stage (global);

    // CdosStageInputMode input_mode;

    self->actor = actor;
    self->prevFocusedWindow = meta_display_get_focus_window (display);
    self->prevKeyFocusActor = clutter_stage_get_key_focus (global_stage);

    // g_object_get (global, "stage-input-mode", &input_mode, NULL);

    /*if (input_mode == CDOS_STAGE_INPUT_MODE_NONREACTIVE || input_mode == CDOS_STAGE_INPUT_MODE_NORMAL) {
        cdos_global_set_stage_input_mode (global, CDOS_STAGE_INPUT_MODE_FOCUSED);
    }*/

    self->capturedEventId = g_signal_connect (global_stage, "captured-event", G_CALLBACK (onCapturedEvent_cb), self);
    self->stageInputModeChangedId =
        g_signal_connect (global, "notify::stage-input-mode", G_CALLBACK (stageInputModeChanged_cb), self);
    self->focusActorChangedId =
        g_signal_connect (global_stage, "notify::key-focus", G_CALLBACK (focusActorChanged_cb), self);

    self->hasFocus = TRUE;

    st_widget_navigate_focus (ST_WIDGET (self->actor), NULL, GTK_DIR_TAB_FORWARD, FALSE);
    g_signal_emit_by_name (self, "focus-grabbed");
}

void
cdos_focus_grabber_ungrab_focus (CdosFocusGrabber *self)
{
    g_return_if_fail (CDOS_IS_FOCUS_GRABBER (self));
    if (!self->hasFocus)
        return;

    CdosGlobal *global = cdos_global_get ();
    display = cdos_global_get_display (global);
    global_stage = cdos_global_get_stage (global);

    if (self->focusActorChangedId > 0)
    {
        g_signal_handler_disconnect (global_stage, self->focusActorChangedId);

        self->focusActorChangedId = 0;
    }

    if (self->stageInputModeChangedId)
    {
        g_signal_handler_disconnect (global, self->focusActorChangedId);

        self->stageInputModeChangedId = 0;
    }

    if (self->capturedEventId > 0)
    {
        g_signal_handler_disconnect (global_stage, self->capturedEventId);

        self->capturedEventId = 0;
    }

    self->hasFocus = FALSE;

    g_signal_emit_by_name (self, "focus-ungrabbed");

    if (self->prevFocusedWindow && !meta_display_get_focus_window (display))
    {
        meta_display_set_input_focus_window (
            display, self->prevFocusedWindow, FALSE, cdos_global_get_current_time (global));

        self->prevFocusedWindow = NULL;
    }

    if (self->prevKeyFocusActor)
    {
        clutter_stage_set_key_focus (global_stage, self->prevKeyFocusActor);

        self->prevKeyFocusActor = NULL;
    }
    else
    {
        // We don't want to keep any actor inside the previously focused actor focused.
        ClutterActor *focusedActor = clutter_stage_get_key_focus (global_stage);

        if (focusedActor && clutter_actor_contains (self->actor, focusedActor))
        {
            clutter_stage_set_key_focus (global_stage, NULL);
        }
    }

    if (!self->togglingFocusGrabMode)
        self->actor = NULL;
}
