#include <gtk/gtk.h>
#include <stdbool.h>
#include <math.h>

static GtkIMContext* context;
static GtkWidget* textView;
static GtkWidget* textScroller;
static GtkWidget* logEventsToggle;
static bool needToScroll;
static bool indent;

static void append_to_text_view(const char* fmt, ...) __attribute__ ((format(printf, 1, 2)));
static void append_to_text_view(const char* fmt, ...) {
	if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(logEventsToggle))) {
		return;
	}

	GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(textView));
	char* text = NULL;
	va_list args;
	va_start(args, fmt);
	vasprintf(&text, fmt, args);
	va_end(args);

	GtkTextIter iter = {0};
	gtk_text_buffer_get_end_iter(buffer, &iter);
	gtk_text_buffer_place_cursor(buffer, &iter);
	if (indent) gtk_text_buffer_insert_at_cursor(buffer, "    ", -1);
	gtk_text_buffer_insert_at_cursor(buffer, text, -1);
	needToScroll = true;
	free(text);
}

static void key_event_handler(GtkWidget* self, GdkEventKey* event, gpointer data) {
	append_to_text_view("%s keyval=%-5u keycode=%-3u state=0x%-8X time=%u\n",
		event->type == GDK_KEY_PRESS ? "press  " : "release",
		event->keyval,
		event->hardware_keycode,
		event->state,
		event->time);
	indent = true;
	bool filtered = gtk_im_context_filter_keypress(context, event);
	indent = false;
	append_to_text_view("  filtered = %s\n",filtered?"true":"false");
}

// This is a bit of a silly way of scrolling to the bottom
// whenever we add anything... but if we just scroll after inserting
// text it doesn't work since the layout hasn't been recomputed yet.
static gboolean scroll_if_needed(GtkWidget* self, GdkFrameClock* frame_clock, gpointer data) {
	if (!needToScroll) return G_SOURCE_CONTINUE;
	GtkAdjustment* adjustment = gtk_scrolled_window_get_vadjustment(
		GTK_SCROLLED_WINDOW(textScroller));
	gtk_adjustment_set_value(adjustment, INFINITY);
	return G_SOURCE_CONTINUE;
}

static void commit_handler(GtkIMContext* self, char* str, gpointer data) {
	append_to_text_view("commit %s\n", str);
}

static void preedit_handler(GtkIMContext* self, const char* type) {
	char* str = NULL;
	PangoAttrList* attrs = NULL;
	int cursor_pos = 0;
	gtk_im_context_get_preedit_string(context, &str, &attrs, &cursor_pos);
	append_to_text_view("preedit-%-7s \"%s\" cursor=%d\n", type, str, cursor_pos);
	g_free(str);
	pango_attr_list_unref(attrs);
}

static void reset_handler(GtkButton* self, gpointer data) {
	append_to_text_view("reset\n");
	indent = true;
	gtk_im_context_reset(context);
	indent = false;
	append_to_text_view("  end reset\n");
}

static void clear_handler(GtkButton* self, gpointer data) {
	GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(textView));
	gtk_text_buffer_set_text(buffer, "", 0);
}

static void activate(GtkApplication* app, gpointer data) {
	GtkWidget* window = gtk_application_window_new(app);

	gtk_window_set_title(GTK_WINDOW(window), "gtkimlog");
	gtk_window_set_default_size(GTK_WINDOW(window), 640, 480);
	gtk_widget_set_size_request(window, 640, 480);

	GtkWidget* rootBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_container_add(GTK_CONTAINER(window), rootBox);

	GtkWidget* optionsBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_container_add(GTK_CONTAINER(rootBox), optionsBox);
	GtkWidget* contextIDLabel = gtk_label_new("");
	gtk_container_add(GTK_CONTAINER(optionsBox), contextIDLabel);
	logEventsToggle = gtk_check_button_new_with_label("Log events");
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(logEventsToggle), TRUE);
	gtk_container_add(GTK_CONTAINER(optionsBox), logEventsToggle);

	GtkWidget* resetButton = gtk_button_new_with_label("Reset IM context");
	gtk_container_add(GTK_CONTAINER(optionsBox), resetButton);
	g_signal_connect(resetButton, "clicked", G_CALLBACK(reset_handler), NULL);

	GtkWidget* clearButton = gtk_button_new_with_label("Clear log");
	gtk_container_add(GTK_CONTAINER(optionsBox), clearButton);
	g_signal_connect(clearButton, "clicked", G_CALLBACK(clear_handler), NULL);

	textScroller = gtk_scrolled_window_new(NULL, NULL);
	gtk_container_add(GTK_CONTAINER(rootBox), textScroller);
	gtk_widget_set_hexpand(textScroller, TRUE);
	textView = gtk_text_view_new();
	gtk_text_view_set_editable(GTK_TEXT_VIEW(textView), FALSE);

	GtkCssProvider* cssProvider = gtk_css_provider_new();
	gtk_css_provider_load_from_data(cssProvider, "textview{font-family:monospace;}", -1, NULL);
	// Annoyingly, this doesn't work for some themes:
	//gtk_text_view_set_monospace(GTK_TEXT_VIEW(textView), TRUE);
	gtk_style_context_add_provider(
		gtk_widget_get_style_context(textView),
		GTK_STYLE_PROVIDER(cssProvider),
		GTK_STYLE_PROVIDER_PRIORITY_USER);
	gtk_container_add(GTK_CONTAINER(textScroller), textView);
	gtk_widget_add_tick_callback(textView, scroll_if_needed, NULL, NULL);

	g_signal_connect(window, "key-press-event", G_CALLBACK(key_event_handler), NULL);
	g_signal_connect(window, "key-release-event", G_CALLBACK(key_event_handler), NULL);

	gtk_widget_show_all(window);

	// This has to go after gtk_widget_show_all, otherwise
	// gtk_widget_get_window returns NULL!!
	context = gtk_im_multicontext_new();
	gtk_im_context_focus_in(context);
	gtk_im_context_set_client_window(context, gtk_widget_get_window(window));
	g_signal_connect(context, "commit", G_CALLBACK(commit_handler), NULL);
	g_signal_connect(context, "preedit-changed", G_CALLBACK(preedit_handler), "changed");
	g_signal_connect(context, "preedit-start", G_CALLBACK(preedit_handler), "start");
	g_signal_connect(context, "preedit-end", G_CALLBACK(preedit_handler), "end");
	char* contextID = NULL;
	asprintf(&contextID, "Context ID: %s",
		gtk_im_multicontext_get_context_id(GTK_IM_MULTICONTEXT(context)));
	gtk_label_set_text(GTK_LABEL(contextIDLabel), contextID);
	free(contextID);
}

int main(int argc, char** argv) {
	GtkApplication* app = gtk_application_new(
		"com.pommicket.gtkimlog", G_APPLICATION_DEFAULT_FLAGS);
	g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
	int status = g_application_run(G_APPLICATION(app), argc, argv);
	g_object_unref(app);
	return status;
}
