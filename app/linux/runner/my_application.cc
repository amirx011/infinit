#include "my_application.h"

#include <flutter_linux/flutter_linux.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include <cerrno>
#include <sys/wait.h>
#include <unistd.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/gdkx.h>
#endif

#include "flutter/generated_plugin_registrant.h"

struct _MyApplication {
  GtkApplication parent_instance;
  char** dart_entrypoint_arguments;
};

G_DEFINE_TYPE(MyApplication, my_application, GTK_TYPE_APPLICATION)

// Loads the brand icons that ship inside the bundle.  A list of sizes lets
// GTK/X11 pick a crisp icon for the title bar, taskbar and app switcher
// instead of downscaling one large bitmap.
static void my_application_set_brand_icon(GtkWindow* window) {
  g_autofree gchar* exe_path = g_file_read_link("/proc/self/exe", nullptr);
  if (exe_path == nullptr) {
    return;
  }
  g_autofree gchar* exe_dir = g_path_get_dirname(exe_path);
  const gchar* names[] = {
      "infinit-icon-16.png",  "infinit-icon-24.png",
      "infinit-icon-32.png",  "infinit-icon-48.png",
      "infinit-icon-64.png",  "infinit-icon-96.png",
      "infinit-icon-128.png", "infinit-icon-192.png",
      "infinit-icon-256.png",
  };
  GList* icons = nullptr;
  for (gsize i = 0; i < G_N_ELEMENTS(names); i++) {
    g_autofree gchar* path = g_build_filename(
        exe_dir, "data/flutter_assets/assets/branding", names[i], nullptr);
    if (!g_file_test(path, G_FILE_TEST_EXISTS)) {
      continue;
    }
    GError* error = nullptr;
    GdkPixbuf* pixbuf = gdk_pixbuf_new_from_file(path, &error);
    if (pixbuf != nullptr) {
      icons = g_list_append(icons, pixbuf);
    } else if (error != nullptr) {
      g_error_free(error);
    }
  }
  if (icons != nullptr) {
    gtk_window_set_icon_list(window, icons);
    gtk_window_set_default_icon_list(icons);
    g_list_free_full(icons, g_object_unref);
  }
}

// The app's own palette drives the title bar so it blends with the sidebar
// instead of the desktop theme.  Defaults mirror the dark charcoal gutter (the
// app's startup theme); Dart refines them through `infinit/system_ui`.
static gboolean g_chrome_dark = TRUE;
static guint32 g_chrome_background = 0xFF141414;
static guint32 g_chrome_foreground = 0xFFECECEC;
static guint32 g_chrome_muted = 0xFF9A9A9A;
static guint32 g_chrome_line = 0xFF2B2B2B;

// Modern, borderless window buttons for the custom header bar.  The system
// decorations are replaced so the title bar matches the app instead of the
// desktop theme, while the icons stay symbolic and follow the GTK theme.
static void my_application_apply_window_css(void) {
  static GtkCssProvider* provider = nullptr;
  const gdouble hover = g_chrome_dark ? 0.14 : 0.08;
  const gdouble active = g_chrome_dark ? 0.24 : 0.14;
  g_autofree gchar* css = g_strdup_printf(
      "headerbar.infinit-header {"
      "  min-height: 48px;"
      "  padding: 0 6px;"
      "  border-radius: 0;"
      "  border: none;"
      "  border-bottom: 1px solid #%06x;"
      "  box-shadow: none;"
      "  background-image: none;"
      "  background-color: #%06x;"
      "  color: #%06x;"
      "}"
      "headerbar.infinit-header:backdrop {"
      "  background-color: #%06x;"
      "  color: #%06x;"
      "}"
      "headerbar.infinit-header .title {"
      "  color: #%06x;"
      "  font-weight: 700;"
      "}"
      "headerbar.infinit-header .subtitle {"
      "  color: #%06x;"
      "  font-size: 11px;"
      "}"
      ".infinit-window-button {"
      "  min-width: 32px;"
      "  min-height: 32px;"
      "  padding: 0;"
      "  margin: 0 1px;"
      "  border-radius: 9px;"
      "  background-image: none;"
      "  background-color: transparent;"
      "  border: 1px solid transparent;"
      "  box-shadow: none;"
      "  color: #%06x;"
      "}"
      ".infinit-window-button:hover {"
      "  background-color: rgba(128, 128, 128, %.2f);"
      "  border-color: rgba(128, 128, 128, 0.12);"
      "}"
      ".infinit-window-button:active {"
      "  background-color: rgba(128, 128, 128, %.2f);"
      "}"
      ".infinit-window-button.close:hover {"
      "  background-color: #e01b24;"
      "  border-color: #c01c28;"
      "  color: #ffffff;"
      "}"
      ".infinit-window-button.close:active {"
      "  background-color: #c01c28;"
      "  color: #ffffff;"
      "}",
      g_chrome_line & 0xFFFFFF,
      g_chrome_background & 0xFFFFFF, g_chrome_muted & 0xFFFFFF,
      g_chrome_background & 0xFFFFFF, g_chrome_muted & 0xFFFFFF,
      g_chrome_foreground & 0xFFFFFF, g_chrome_muted & 0xFFFFFF,
      g_chrome_muted & 0xFFFFFF, hover, active);
  if (provider == nullptr) {
    provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider, css, -1, nullptr);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  } else {
    gtk_css_provider_load_from_data(provider, css, -1, nullptr);
  }
}

typedef enum {
  INFINIT_WINDOW_ICON_MINIMIZE,
  INFINIT_WINDOW_ICON_MAXIMIZE,
  INFINIT_WINDOW_ICON_RESTORE,
  INFINIT_WINDOW_ICON_CLOSE
} InfinitWindowIcon;

// Symbolic names differ between distro icon themes; try the widely used ones
// in order and let the draw callback above take over when none exists.
static const gchar* const* my_application_window_icon_names(
    InfinitWindowIcon icon) {
  static const gchar* const minimize[] = {"window-minimize-symbolic",
                                          "window-minimize",
                                          "list-remove-symbolic", nullptr};
  static const gchar* const maximize[] = {"window-maximize-symbolic",
                                          "window-maximize", nullptr};
  static const gchar* const restore[] = {"window-restore-symbolic",
                                         "window-restore", nullptr};
  static const gchar* const close[] = {"window-close-symbolic", "window-close",
                                       nullptr};
  switch (icon) {
    case INFINIT_WINDOW_ICON_MINIMIZE:
      return minimize;
    case INFINIT_WINDOW_ICON_MAXIMIZE:
      return maximize;
    case INFINIT_WINDOW_ICON_RESTORE:
      return restore;
    case INFINIT_WINDOW_ICON_CLOSE:
      return close;
  }
  return close;
}

// KDE's window decoration assets use their own stems, and the restore glyph
// is called "maximized" there.
static const gchar* my_application_window_icon_stem(InfinitWindowIcon icon) {
  switch (icon) {
    case INFINIT_WINDOW_ICON_MINIMIZE:
      return "minimize";
    case INFINIT_WINDOW_ICON_MAXIMIZE:
      return "maximize";
    case INFINIT_WINDOW_ICON_RESTORE:
      return "maximized";
    case INFINIT_WINDOW_ICON_CLOSE:
      return "close";
  }
  return "close";
}

static gboolean my_application_is_kde(void) {
  const gchar* desktop = g_getenv("XDG_CURRENT_DESKTOP");
  if (desktop != nullptr && g_strrstr(desktop, "KDE") != nullptr) {
    return TRUE;
  }
  const gchar* session = g_getenv("DESKTOP_SESSION");
  if (session != nullptr &&
      (g_strrstr(session, "plasma") != nullptr ||
       g_strrstr(session, "kde") != nullptr)) {
    return TRUE;
  }
  return g_strcmp0(g_getenv("KDE_FULL_SESSION"), "true") == 0;
}

static GdkPixbuf* my_application_load_icon_file(const gchar* path,
                                                gint pixel_size) {
  if (!g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
    return nullptr;
  }
  g_autoptr(GError) error = nullptr;
  return gdk_pixbuf_new_from_file_at_scale(path, pixel_size, pixel_size, TRUE,
                                           &error);
}

// Finds the glyph the desktop itself uses for window buttons. KDE's KWin
// decorations are not part of the icon theme, so on Plasma the GTK assets
// generated by kde-gtk-config (or the active Breeze theme assets) win; other
// desktops resolve the icon theme, and only when nothing exists does the
// Cairo fallback draw the primitive shapes.
static GdkPixbuf* my_application_load_window_icon(InfinitWindowIcon icon,
                                                   gint pixel_size) {
  const gchar* stem = my_application_window_icon_stem(icon);
  const gboolean kde = my_application_is_kde();
  if (kde) {
    g_autofree gchar* generated = g_build_filename(
        g_get_user_config_dir(), "gtk-3.0", "assets", nullptr);
    g_autofree gchar* name = g_strdup_printf("%s-normal.svg", stem);
    g_autofree gchar* path = g_build_filename(generated, name, nullptr);
    if (GdkPixbuf* pixbuf = my_application_load_icon_file(path, pixel_size)) {
      return pixbuf;
    }
    const gchar* themes[] = {g_chrome_dark ? "Breeze-Dark" : "Breeze",
                             g_chrome_dark ? "Breeze" : "Breeze-Dark"};
    const gchar* const* data_dirs = g_get_system_data_dirs();
    for (gsize t = 0; t < G_N_ELEMENTS(themes); t++) {
      for (gsize d = 0; data_dirs[d] != nullptr; d++) {
        g_autofree gchar* breeze = g_build_filename(
            data_dirs[d], "themes", themes[t], "assets", nullptr);
        g_autofree gchar* breeze_name =
            g_strdup_printf("breeze-%s-symbolic.svg", stem);
        g_autofree gchar* breeze_path =
            g_build_filename(breeze, breeze_name, nullptr);
        if (GdkPixbuf* pixbuf =
                my_application_load_icon_file(breeze_path, pixel_size)) {
          return pixbuf;
        }
      }
    }
  }

  GtkIconTheme* theme = gtk_icon_theme_get_default();
  for (const gchar* const* name = my_application_window_icon_names(icon);
       *name != nullptr; ++name) {
    GtkIconInfo* info = gtk_icon_theme_lookup_icon(
        theme, *name, pixel_size,
        static_cast<GtkIconLookupFlags>(GTK_ICON_LOOKUP_FORCE_SIZE |
                                        GTK_ICON_LOOKUP_GENERIC_FALLBACK));
    if (info == nullptr) {
      continue;
    }
    g_autoptr(GError) error = nullptr;
    GdkPixbuf* pixbuf = gtk_icon_info_load_icon(info, &error);
    g_object_unref(info);
    if (pixbuf != nullptr) {
      return pixbuf;
    }
  }
  return nullptr;
}

// Draws the resolved system glyph as an alpha mask tinted with the button's
// current CSS colour; falls back to hand-drawn primitives when the desktop
// ships no usable icon.
static gboolean my_application_draw_window_icon(GtkWidget* widget,
                                                cairo_t* cr,
                                                gpointer data) {
  (void)data;
  GtkWidget* owner = gtk_widget_get_parent(widget);
  if (owner == nullptr) {
    owner = widget;
  }
  GtkStyleContext* context = gtk_widget_get_style_context(owner);
  GdkRGBA color;
  gtk_style_context_get_color(context, gtk_widget_get_state_flags(owner),
                              &color);

  const InfinitWindowIcon icon = (InfinitWindowIcon)GPOINTER_TO_INT(
      g_object_get_data(G_OBJECT(widget), "infinit-window-icon"));
  const double width = gtk_widget_get_allocated_width(widget);
  const double height = gtk_widget_get_allocated_height(widget);
  const gint scale = gtk_widget_get_scale_factor(widget);
  const double glyph = 18.0;

  GdkPixbuf* pixbuf = my_application_load_window_icon(
      icon, (gint)(glyph * (scale > 0 ? scale : 1) + 0.5));
  if (pixbuf != nullptr) {
    const gint pw = gdk_pixbuf_get_width(pixbuf);
    const gint ph = gdk_pixbuf_get_height(pixbuf);
    cairo_surface_t* surface =
        gdk_cairo_surface_create_from_pixbuf(pixbuf, 1, nullptr);
    if (surface != nullptr && pw > 0 && ph > 0) {
      cairo_save(cr);
      cairo_translate(cr, (width - glyph) / 2.0, (height - glyph) / 2.0);
      cairo_scale(cr, glyph / pw, glyph / ph);
      gdk_cairo_set_source_rgba(cr, &color);
      cairo_mask_surface(cr, surface, 0, 0);
      cairo_restore(cr);
    }
    if (surface != nullptr) {
      cairo_surface_destroy(surface);
    }
    g_object_unref(pixbuf);
    return FALSE;
  }

  const double cx = width / 2.0;
  const double cy = height / 2.0;
  const double half = 4.6;
  gdk_cairo_set_source_rgba(cr, &color);
  cairo_set_line_width(cr, 1.9);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
  switch (icon) {
    case INFINIT_WINDOW_ICON_MINIMIZE:
      cairo_move_to(cr, cx - half, cy);
      cairo_line_to(cr, cx + half, cy);
      break;
    case INFINIT_WINDOW_ICON_MAXIMIZE:
      cairo_rectangle(cr, cx - half, cy - half, 2 * half, 2 * half);
      break;
    case INFINIT_WINDOW_ICON_RESTORE:
      cairo_rectangle(cr, cx - half, cy - half + 2, 2 * half - 2,
                      2 * half - 2);
      cairo_rectangle(cr, cx - half + 2, cy - half, 2 * half - 2,
                      2 * half - 2);
      break;
    case INFINIT_WINDOW_ICON_CLOSE:
      cairo_move_to(cr, cx - half, cy - half);
      cairo_line_to(cr, cx + half, cy + half);
      cairo_move_to(cr, cx + half, cy - half);
      cairo_line_to(cr, cx - half, cy + half);
      break;
  }
  cairo_stroke(cr);
  return FALSE;
}

static void my_application_set_window_button_icon(GtkButton* button,
                                                  InfinitWindowIcon icon) {
  GtkWidget* drawing = gtk_button_get_image(button);
  if (drawing == nullptr || !GTK_IS_DRAWING_AREA(drawing)) {
    drawing = gtk_drawing_area_new();
    gtk_widget_set_size_request(drawing, 20, 20);
    g_signal_connect(drawing, "draw",
                     G_CALLBACK(my_application_draw_window_icon), nullptr);
    gtk_widget_show(drawing);
    gtk_button_set_image(button, drawing);
  }
  g_object_set_data(G_OBJECT(drawing), "infinit-window-icon",
                    GINT_TO_POINTER((gint)icon));
  gtk_widget_queue_draw(drawing);
}

static void my_application_window_button_state_changed(GtkWidget* widget,
                                                       GtkStateFlags previous,
                                                       gpointer data) {
  (void)previous;
  (void)data;
  GtkWidget* drawing = gtk_button_get_image(GTK_BUTTON(widget));
  if (drawing != nullptr) {
    gtk_widget_queue_draw(drawing);
  }
}

static GtkButton* my_application_window_button(InfinitWindowIcon icon,
                                               const gchar* tooltip,
                                               const gchar* css_class) {
  GtkButton* button = GTK_BUTTON(gtk_button_new());
  gtk_button_set_relief(button, GTK_RELIEF_NONE);
  gtk_widget_set_tooltip_text(GTK_WIDGET(button), tooltip);
  gtk_widget_set_valign(GTK_WIDGET(button), GTK_ALIGN_CENTER);
  gtk_widget_set_focus_on_click(GTK_WIDGET(button), FALSE);
  GtkStyleContext* context = gtk_widget_get_style_context(GTK_WIDGET(button));
  gtk_style_context_add_class(context, "infinit-window-button");
  if (css_class != nullptr) {
    gtk_style_context_add_class(context, css_class);
  }
  g_signal_connect(button, "state-flags-changed",
                   G_CALLBACK(my_application_window_button_state_changed),
                   nullptr);
  my_application_set_window_button_icon(button, icon);
  return button;
}

static void my_application_minimize(GtkButton* button, gpointer data) {
  (void)button;
  gtk_window_iconify(GTK_WINDOW(data));
}

static void my_application_update_maximize_icon(GtkWindow* window) {
  GtkButton* button = GTK_BUTTON(
      g_object_get_data(G_OBJECT(window), "infinit-maximize-button"));
  if (button == nullptr) {
    return;
  }
  my_application_set_window_button_icon(
      button, gtk_window_is_maximized(window) ? INFINIT_WINDOW_ICON_RESTORE
                                              : INFINIT_WINDOW_ICON_MAXIMIZE);
}

static void my_application_toggle_maximize(GtkButton* button, gpointer data) {
  (void)button;
  GtkWindow* window = GTK_WINDOW(data);
  if (gtk_window_is_maximized(window)) {
    gtk_window_unmaximize(window);
  } else {
    gtk_window_maximize(window);
  }
  my_application_update_maximize_icon(window);
}

static gboolean my_application_window_state_changed(GtkWidget* widget,
                                                     GdkEventWindowState* event,
                                                     gpointer data) {
  (void)event;
  (void)data;
  my_application_update_maximize_icon(GTK_WINDOW(widget));
  return FALSE;
}

static void my_application_close(GtkButton* button, gpointer data) {
  (void)button;
  gtk_window_close(GTK_WINDOW(data));
}

static GtkHeaderBar* my_application_build_header_bar(GtkWindow* window) {
  GtkHeaderBar* header_bar = GTK_HEADER_BAR(gtk_header_bar_new());
  gtk_widget_show(GTK_WIDGET(header_bar));
  gtk_style_context_add_class(gtk_widget_get_style_context(GTK_WIDGET(header_bar)),
                              "infinit-header");
  gtk_header_bar_set_title(header_bar, "infinit");
  gtk_header_bar_set_subtitle(header_bar, "Offline Mathematics Studio");
  gtk_header_bar_set_show_close_button(header_bar, FALSE);
  gtk_header_bar_set_decoration_layout(header_bar, "");

  GtkWidget* controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_widget_set_valign(controls, GTK_ALIGN_CENTER);
  gtk_widget_show(controls);

  GtkButton* minimize = my_application_window_button(
      INFINIT_WINDOW_ICON_MINIMIZE, "Minimize", nullptr);
  GtkButton* maximize = my_application_window_button(
      INFINIT_WINDOW_ICON_MAXIMIZE, "Maximize", nullptr);
  GtkButton* close = my_application_window_button(
      INFINIT_WINDOW_ICON_CLOSE, "Close", "close");

  g_object_set_data(G_OBJECT(window), "infinit-maximize-button", maximize);

  g_signal_connect(minimize, "clicked",
                   G_CALLBACK(my_application_minimize), window);
  g_signal_connect(maximize, "clicked",
                   G_CALLBACK(my_application_toggle_maximize), window);
  g_signal_connect(close, "clicked", G_CALLBACK(my_application_close), window);

  gtk_box_pack_start(GTK_BOX(controls), GTK_WIDGET(minimize), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(controls), GTK_WIDGET(maximize), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(controls), GTK_WIDGET(close), FALSE, FALSE, 0);
  gtk_widget_show(GTK_WIDGET(minimize));
  gtk_widget_show(GTK_WIDGET(maximize));
  gtk_widget_show(GTK_WIDGET(close));
  gtk_header_bar_pack_end(header_bar, controls);

  g_signal_connect(window, "window-state-event",
                   G_CALLBACK(my_application_window_state_changed), nullptr);
  return header_bar;
}

// One method channel for desktop import: OS drag-and-drop pushes a path down to
// Dart, and Ctrl+V asks this process for an image or a file path from the
// clipboard. Keeping it here means no extra plugin and no network.
static FlMethodChannel* g_import_channel = nullptr;
static FlMethodChannel* g_system_ui_channel = nullptr;
static FlMethodChannel* g_secure_keys_channel = nullptr;

static void prune_old_pastes(const gchar* directory) {
  GDir* dir = g_dir_open(directory, 0, nullptr);
  if (dir == nullptr) return;
  const gint64 now = g_get_real_time();
  const gint64 max_age = (gint64)24 * 60 * 60 * G_USEC_PER_SEC;
  const gchar* name = nullptr;
  while ((name = g_dir_read_name(dir)) != nullptr) {
    if (!g_str_has_prefix(name, "paste-") ||
        !g_str_has_suffix(name, ".png")) {
      continue;
    }
    g_autofree gchar* path = g_build_filename(directory, name, nullptr);
    GStatBuf stat_buf;
    if (g_stat(path, &stat_buf) != 0) continue;
    const gint64 modified = (gint64)stat_buf.st_mtime * G_USEC_PER_SEC;
    if (now - modified > max_age) {
      g_unlink(path);
    }
  }
  g_dir_close(dir);
}

// Saves the clipboard image as a temporary PNG and returns its path. Falls back
// to a pasted file path or file:// URI, which is what file managers put on the
// clipboard for a copied image file.
static gchar* clipboard_import_path(void) {
  GtkClipboard* clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
  GdkPixbuf* pixbuf = gtk_clipboard_wait_for_image(clipboard);
  if (pixbuf != nullptr) {
    gchar* directory = g_build_filename(g_get_tmp_dir(), "infinit-paste", nullptr);
    g_mkdir_with_parents(directory, 0700);
    prune_old_pastes(directory);
    gchar* name = g_strdup_printf("paste-%" G_GINT64_FORMAT ".png",
                                  g_get_real_time());
    gchar* path = g_build_filename(directory, name, nullptr);
    gboolean saved = FALSE;
    g_autoptr(GError) error = nullptr;
    if (gdk_pixbuf_save(pixbuf, path, "png", &error, nullptr)) {
      saved = TRUE;
    } else if (error != nullptr) {
      g_warning("Failed to save clipboard image: %s", error->message);
    }
    g_object_unref(pixbuf);
    g_free(name);
    g_free(directory);
    if (saved) return path;
    g_free(path);
    return nullptr;
  }

  gchar* text = gtk_clipboard_wait_for_text(clipboard);
  if (text == nullptr) return nullptr;
  g_strstrip(text);
  for (gchar* p = text; *p != '\0'; ++p) {
    if (*p == '\n' || *p == '\r') {
      *p = '\0';
      break;
    }
  }
  g_strstrip(text);
  gchar* path = nullptr;
  if (g_str_has_prefix(text, "file://")) {
    path = g_filename_from_uri(text, nullptr, nullptr);
  } else if (g_file_test(text, G_FILE_TEST_IS_REGULAR)) {
    path = g_strdup(text);
  }
  g_free(text);
  return path;
}

static GdkPixbuf* load_theme_icon(const gchar* name, gint size) {
  GtkIconTheme* theme = gtk_icon_theme_get_default();
  GtkIconInfo* info = gtk_icon_theme_lookup_icon(
      theme, name, size,
      static_cast<GtkIconLookupFlags>(GTK_ICON_LOOKUP_FORCE_SIZE |
                                      GTK_ICON_LOOKUP_GENERIC_FALLBACK));
  if (info == nullptr) {
    return nullptr;
  }
  GError* error = nullptr;
  GdkPixbuf* pixbuf = gtk_icon_info_load_icon(info, &error);
  if (pixbuf == nullptr && error != nullptr) {
    g_error_free(error);
  }
  g_object_unref(info);
  return pixbuf;
}

static gboolean read_chrome_color(FlValue* args, const gchar* key,
                                  guint32* out) {
  FlValue* value = fl_value_lookup_string(args, key);
  if (value == nullptr || fl_value_get_type(value) != FL_VALUE_TYPE_INT) {
    return FALSE;
  }
  const gint64 raw = fl_value_get_int(value);
  if (raw < 0) {
    return FALSE;
  }
  *out = (guint32)raw;
  return TRUE;
}

// Dart asks for an icon by semantic name list (open menu, close window) and
// sends the active palette so the title bar keeps the app's colours. Icons
// come from the active GTK icon theme; the first name it resolves wins and
// the PNG bytes go back to Flutter for tinting with the app palette.
static void system_ui_method_call_cb(FlMethodChannel* channel,
                                     FlMethodCall* method_call,
                                     gpointer user_data) {
  const gchar* method = fl_method_call_get_name(method_call);
  g_autoptr(FlMethodResponse) response = nullptr;
  if (g_strcmp0(method, "chrome") == 0) {
    FlValue* args = fl_method_call_get_args(method_call);
    if (args != nullptr && fl_value_get_type(args) == FL_VALUE_TYPE_MAP) {
      FlValue* dark = fl_value_lookup_string(args, "dark");
      if (dark != nullptr && fl_value_get_type(dark) == FL_VALUE_TYPE_BOOL) {
        g_chrome_dark = fl_value_get_bool(dark);
      }
      read_chrome_color(args, "background", &g_chrome_background);
      read_chrome_color(args, "foreground", &g_chrome_foreground);
      read_chrome_color(args, "muted", &g_chrome_muted);
      read_chrome_color(args, "line", &g_chrome_line);
    }
    my_application_apply_window_css();
    response = FL_METHOD_RESPONSE(
        fl_method_success_response_new(fl_value_new_null()));
  } else if (g_strcmp0(method, "icon") != 0) {
    response = FL_METHOD_RESPONSE(fl_method_not_implemented_response_new());
  } else {
    FlValue* args = fl_method_call_get_args(method_call);
    FlValue* names = nullptr;
    gint size = 96;
    if (args != nullptr && fl_value_get_type(args) == FL_VALUE_TYPE_MAP) {
      names = fl_value_lookup_string(args, "names");
      FlValue* requested_size = fl_value_lookup_string(args, "size");
      if (requested_size != nullptr &&
          fl_value_get_type(requested_size) == FL_VALUE_TYPE_INT) {
        const gint64 value = fl_value_get_int(requested_size);
        if (value > 0 && value <= 512) {
          size = (gint)value;
        }
      }
    }
    GdkPixbuf* pixbuf = nullptr;
    if (names != nullptr && fl_value_get_type(names) == FL_VALUE_TYPE_LIST) {
      const size_t count = fl_value_get_length(names);
      for (size_t i = 0; i < count && pixbuf == nullptr; i++) {
        FlValue* name = fl_value_get_list_value(names, i);
        if (name == nullptr ||
            fl_value_get_type(name) != FL_VALUE_TYPE_STRING) {
          continue;
        }
        pixbuf = load_theme_icon(fl_value_get_string(name), size);
      }
    }
    if (pixbuf == nullptr) {
      response = FL_METHOD_RESPONSE(
          fl_method_success_response_new(fl_value_new_null()));
    } else {
      gchar* buffer = nullptr;
      gsize buffer_size = 0;
      g_autoptr(GError) error = nullptr;
      if (gdk_pixbuf_save_to_buffer(pixbuf, &buffer, &buffer_size, "png",
                                    &error, nullptr)) {
        g_autoptr(FlValue) bytes = fl_value_new_uint8_list(
            (const uint8_t*)buffer, buffer_size);
        response = FL_METHOD_RESPONSE(fl_method_success_response_new(bytes));
      } else {
        response = FL_METHOD_RESPONSE(fl_method_error_response_new(
            "icon_encode_failed",
            error != nullptr ? error->message : "Could not encode icon",
            nullptr));
      }
      g_free(buffer);
      g_object_unref(pixbuf);
    }
  }
  g_autoptr(GError) error = nullptr;
  if (!fl_method_call_respond(method_call, response, &error)) {
    g_warning("Failed to respond to system UI call: %s", error->message);
  }
}


// Secure API keys use the freedesktop Secret Service through secret-tool.
// Nothing is written to a plaintext file: if the keyring or secret-tool is
// unavailable the handler returns KEYRING_UNAVAILABLE and Dart decides
// between an explicit error and RAM-only session storage.
static gchar** secure_key_argv(const gchar* verb, const gchar* key) {
  gchar** argv = g_new0(gchar*, 8);
  argv[0] = g_strdup("secret-tool");
  argv[1] = g_strdup(verb);
  if (g_strcmp0(verb, "store") == 0) {
    argv[2] = g_strdup("--label=Infinit assistant API key");
    argv[3] = g_strdup("service");
    argv[4] = g_strdup("infinit");
    argv[5] = g_strdup("key");
    argv[6] = g_strdup(key);
  } else {
    argv[2] = g_strdup("service");
    argv[3] = g_strdup("infinit");
    argv[4] = g_strdup("key");
    argv[5] = g_strdup(key);
  }
  return argv;
}

static gboolean secure_keyring_available(void) {
  gchar** argv = secure_key_argv("lookup", "__infinit_probe__");
  gchar* out = nullptr;
  gchar* err = nullptr;
  gint status = 0;
  g_autoptr(GError) error = nullptr;
  gboolean spawned = g_spawn_sync(
      nullptr, argv, nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
      &out, &err, &status, &error);
  g_strfreev(argv);
  if (!spawned) {
    g_clear_error(&error);
    return FALSE;
  }
  gboolean ok = FALSE;
  if (g_spawn_check_wait_status(status, &error) || (err == nullptr || *err == '\0')) {
    ok = (err == nullptr || *err == '\0');
  }
  g_clear_error(&error);
  g_free(out);
  g_free(err);
  return ok;
}

static gboolean secure_key_store(const gchar* key, const gchar* value, GError** error) {
  gchar** argv = secure_key_argv("store", key);
  gint in_fd = -1;
  gint out_fd = -1;
  gint err_fd = -1;
  GPid pid = 0;
  gboolean ok = g_spawn_async_with_pipes(
      nullptr, argv, nullptr,
      static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH |
                               G_SPAWN_DO_NOT_REAP_CHILD |
                               G_SPAWN_STDOUT_TO_DEV_NULL |
                               G_SPAWN_STDERR_TO_DEV_NULL),
      nullptr, nullptr, &pid, &in_fd, &out_fd, &err_fd, error);
  g_strfreev(argv);
  if (!ok) return FALSE;
  const gchar* data = value;
  gsize remaining = strlen(value);
  while (remaining > 0) {
    ssize_t written = write(in_fd, data, remaining);
    if (written < 0) {
      if (errno == EINTR) continue;
      break;
    }
    data += written;
    remaining -= static_cast<gsize>(written);
  }
  close(in_fd);
  if (out_fd >= 0) close(out_fd);
  if (err_fd >= 0) close(err_fd);
  gint status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) break;
  }
  g_spawn_close_pid(pid);
  if (!g_spawn_check_wait_status(status, error)) return FALSE;
  return TRUE;
}

static gchar* secure_key_lookup(const gchar* key, gboolean* unavailable, GError** error) {
  gchar** argv = secure_key_argv("lookup", key);
  gchar* out = nullptr;
  gchar* err = nullptr;
  gint status = 0;
  g_autoptr(GError) spawn_error = nullptr;
  gboolean spawned = g_spawn_sync(
      nullptr, argv, nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
      &out, &err, &status, &spawn_error);
  g_strfreev(argv);
  if (!spawned) {
    *unavailable = TRUE;
    g_propagate_error(error, g_steal_pointer(&spawn_error));
    g_free(out);
    g_free(err);
    return nullptr;
  }
  if (err != nullptr && *err != '\0') {
    *unavailable = TRUE;
    g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "%s", err);
    g_free(out);
    g_free(err);
    return nullptr;
  }
  gboolean ok = g_spawn_check_wait_status(status, &spawn_error);
  g_clear_error(&spawn_error);
  g_free(err);
  if (!ok) {
    // secret-tool exits non-zero with empty stderr when no key matches.
    g_free(out);
    return nullptr;
  }
  if (out == nullptr) return g_strdup("");
  gsize length = strlen(out);
  while (length > 0 && (out[length - 1] == '\n' || out[length - 1] == '\r')) {
    out[--length] = '\0';
  }
  return out;
}

static gboolean secure_key_clear(const gchar* key) {
  gchar** argv = secure_key_argv("clear", key);
  gint status = 0;
  gboolean spawned = g_spawn_sync(
      nullptr, argv, nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr,
      nullptr, nullptr, &status, nullptr);
  g_strfreev(argv);
  return spawned;
}

static void secure_keys_method_call_cb(FlMethodChannel* channel,
                                       FlMethodCall* method_call,
                                       gpointer user_data) {
  const gchar* method = fl_method_call_get_name(method_call);
  FlValue* args = fl_method_call_get_args(method_call);
  const gchar* key = nullptr;
  const gchar* value = nullptr;
  if (args != nullptr && fl_value_get_type(args) == FL_VALUE_TYPE_MAP) {
    FlValue* key_value = fl_value_lookup_string(args, "key");
    FlValue* value_value = fl_value_lookup_string(args, "value");
    if (key_value != nullptr && fl_value_get_type(key_value) == FL_VALUE_TYPE_STRING) {
      key = fl_value_get_string(key_value);
    }
    if (value_value != nullptr && fl_value_get_type(value_value) == FL_VALUE_TYPE_STRING) {
      value = fl_value_get_string(value_value);
    }
  }
  g_autoptr(FlMethodResponse) response = nullptr;
  if (g_strcmp0(method, "status") == 0) {
    response = FL_METHOD_RESPONSE(fl_method_success_response_new(
        fl_value_new_bool(secure_keyring_available())));
  } else if (g_strcmp0(method, "read") == 0 && key != nullptr) {
    gboolean unavailable = FALSE;
    g_autoptr(GError) error = nullptr;
    gchar* stored = secure_key_lookup(key, &unavailable, &error);
    if (unavailable) {
      response = FL_METHOD_RESPONSE(fl_method_error_response_new(
          "KEYRING_UNAVAILABLE",
          error != nullptr ? error->message : "secure keyring unavailable",
          nullptr));
    } else {
      g_autoptr(FlValue) result = stored == nullptr
          ? fl_value_new_null()
          : fl_value_new_string(stored);
      response = FL_METHOD_RESPONSE(fl_method_success_response_new(result));
    }
    g_free(stored);
  } else if (g_strcmp0(method, "write") == 0 && key != nullptr && value != nullptr) {
    g_autoptr(GError) error = nullptr;
    if (secure_key_store(key, value, &error)) {
      response = FL_METHOD_RESPONSE(fl_method_success_response_new(
          fl_value_new_null()));
    } else {
      response = FL_METHOD_RESPONSE(fl_method_error_response_new(
          "KEYRING_UNAVAILABLE",
          error != nullptr ? error->message : "secure keyring unavailable",
          nullptr));
    }
  } else if (g_strcmp0(method, "delete") == 0 && key != nullptr) {
    if (secure_key_clear(key)) {
      response = FL_METHOD_RESPONSE(fl_method_success_response_new(
          fl_value_new_null()));
    } else {
      response = FL_METHOD_RESPONSE(fl_method_error_response_new(
          "KEYRING_UNAVAILABLE", "secure keyring unavailable", nullptr));
    }
  } else {
    response = FL_METHOD_RESPONSE(fl_method_not_implemented_response_new());
  }
  g_autoptr(GError) error = nullptr;
  if (!fl_method_call_respond(method_call, response, &error)) {
    g_warning("Failed to respond to secure keys call: %s", error->message);
  }
}

static void import_method_call_cb(FlMethodChannel* channel,
                                  FlMethodCall* method_call,
                                  gpointer user_data) {
  const gchar* method = fl_method_call_get_name(method_call);
  g_autoptr(FlMethodResponse) response = nullptr;
  if (g_strcmp0(method, "paste") == 0) {
    g_autofree gchar* path = clipboard_import_path();
    g_autoptr(FlValue) result =
        path == nullptr ? fl_value_new_null() : fl_value_new_string(path);
    response = FL_METHOD_RESPONSE(fl_method_success_response_new(result));
  } else {
    response = FL_METHOD_RESPONSE(fl_method_not_implemented_response_new());
  }
  g_autoptr(GError) error = nullptr;
  if (!fl_method_call_respond(method_call, response, &error)) {
    g_warning("Failed to respond to import call: %s", error->message);
  }
}

static void drag_data_received_cb(GtkWidget* widget, GdkDragContext* context,
                                  gint x, gint y, GtkSelectionData* data,
                                  guint info, guint time, gpointer user_data) {
  gboolean handled = FALSE;
  gchar** uris = gtk_selection_data_get_uris(data);
  if (uris != nullptr && uris[0] != nullptr && g_import_channel != nullptr) {
    g_autofree gchar* path = g_filename_from_uri(uris[0], nullptr, nullptr);
    if (path != nullptr) {
      g_autoptr(FlValue) arguments = fl_value_new_string(path);
      fl_method_channel_invoke_method(g_import_channel, "drop", arguments,
                                      nullptr, nullptr, nullptr);
      handled = TRUE;
    }
    g_strfreev(uris);
  }
  gtk_drag_finish(context, handled, FALSE, time);
}

// Called when first Flutter frame received.
static void first_frame_cb(MyApplication* self, FlView* view) {
  gtk_widget_show(gtk_widget_get_toplevel(GTK_WIDGET(view)));
}

// Implements GApplication::activate.
static void my_application_activate(GApplication* application) {
  MyApplication* self = MY_APPLICATION(application);
  GtkWindow* window =
      GTK_WINDOW(gtk_application_window_new(GTK_APPLICATION(application)));

  // A custom header bar gives every desktop the same three modern window
  // controls (minimize, maximize/restore, close) instead of the toolkit or
  // window-manager defaults.  The bar also keeps the drag area and title.
  my_application_apply_window_css();
  GtkHeaderBar* header_bar = my_application_build_header_bar(window);
  gtk_window_set_titlebar(window, GTK_WIDGET(header_bar));
  gtk_window_set_title(window, "infinit");

  gtk_window_set_default_size(window, 1280, 720);
  my_application_set_brand_icon(window);

  g_autoptr(FlDartProject) project = fl_dart_project_new();
  fl_dart_project_set_dart_entrypoint_arguments(
      project, self->dart_entrypoint_arguments);

  FlView* view = fl_view_new(project);
  GdkRGBA background_color;
  // Match the dark app canvas so startup never flashes pure black.
  gdk_rgba_parse(&background_color, "#181818");
  fl_view_set_background_color(view, &background_color);
  gtk_widget_show(GTK_WIDGET(view));
  gtk_container_add(GTK_CONTAINER(window), GTK_WIDGET(view));

  // Show the window when Flutter renders.
  // Requires the view to be realized so we can start rendering.
  g_signal_connect_swapped(view, "first-frame", G_CALLBACK(first_frame_cb),
                           self);
  gtk_widget_realize(GTK_WIDGET(view));

  fl_register_plugins(FL_PLUGIN_REGISTRY(view));

  // Desktop import: a drop zone on the whole window and a clipboard reader for
  // Ctrl+V. Both reach Dart as paths to normalised images.
  g_autoptr(FlStandardMethodCodec) import_codec = fl_standard_method_codec_new();
  g_import_channel = fl_method_channel_new(
      fl_engine_get_binary_messenger(fl_view_get_engine(view)),
      "infinit/import", FL_METHOD_CODEC(import_codec));
  fl_method_channel_set_method_call_handler(g_import_channel,
                                            import_method_call_cb, nullptr,
                                            nullptr);

  // System menu/close icons for the in-app header: the distro's GTK icon
  // theme is the source of truth instead of Flutter Material glyphs.
  g_autoptr(FlStandardMethodCodec) system_ui_codec =
      fl_standard_method_codec_new();
  g_system_ui_channel = fl_method_channel_new(
      fl_engine_get_binary_messenger(fl_view_get_engine(view)),
      "infinit/system_ui", FL_METHOD_CODEC(system_ui_codec));
  fl_method_channel_set_method_call_handler(
      g_system_ui_channel, system_ui_method_call_cb, nullptr, nullptr);
  g_autoptr(FlStandardMethodCodec) secure_keys_codec =
      fl_standard_method_codec_new();
  g_secure_keys_channel = fl_method_channel_new(
      fl_engine_get_binary_messenger(fl_view_get_engine(view)),
      "ir.infinit/secure_keys", FL_METHOD_CODEC(secure_keys_codec));
  fl_method_channel_set_method_call_handler(
      g_secure_keys_channel, secure_keys_method_call_cb, nullptr, nullptr);
  gtk_drag_dest_set(GTK_WIDGET(window), GTK_DEST_DEFAULT_ALL, nullptr, 0,
                    GDK_ACTION_COPY);
  gtk_drag_dest_add_uri_targets(GTK_WIDGET(window));
  g_signal_connect(window, "drag-data-received",
                   G_CALLBACK(drag_data_received_cb), nullptr);

  gtk_widget_grab_focus(GTK_WIDGET(view));
}

// Implements GApplication::local_command_line.
static gboolean my_application_local_command_line(GApplication* application,
                                                  gchar*** arguments,
                                                  int* exit_status) {
  MyApplication* self = MY_APPLICATION(application);
  // Strip out the first argument as it is the binary name.
  self->dart_entrypoint_arguments = g_strdupv(*arguments + 1);

  g_autoptr(GError) error = nullptr;
  if (!g_application_register(application, nullptr, &error)) {
    g_warning("Failed to register: %s", error->message);
    *exit_status = 1;
    return TRUE;
  }

  g_application_activate(application);
  *exit_status = 0;

  return TRUE;
}

// Implements GApplication::startup.
static void my_application_startup(GApplication* application) {
  // MyApplication* self = MY_APPLICATION(object);

  // Perform any actions required at application startup.

  G_APPLICATION_CLASS(my_application_parent_class)->startup(application);
}

// Implements GApplication::shutdown.
static void my_application_shutdown(GApplication* application) {
  // MyApplication* self = MY_APPLICATION(object);

  // Perform any actions required at application shutdown.
  g_clear_object(&g_import_channel);
  g_clear_object(&g_system_ui_channel);
  g_clear_object(&g_secure_keys_channel);

  G_APPLICATION_CLASS(my_application_parent_class)->shutdown(application);
}

// Implements GObject::dispose.
static void my_application_dispose(GObject* object) {
  MyApplication* self = MY_APPLICATION(object);
  g_clear_pointer(&self->dart_entrypoint_arguments, g_strfreev);
  G_OBJECT_CLASS(my_application_parent_class)->dispose(object);
}

static void my_application_class_init(MyApplicationClass* klass) {
  G_APPLICATION_CLASS(klass)->activate = my_application_activate;
  G_APPLICATION_CLASS(klass)->local_command_line =
      my_application_local_command_line;
  G_APPLICATION_CLASS(klass)->startup = my_application_startup;
  G_APPLICATION_CLASS(klass)->shutdown = my_application_shutdown;
  G_OBJECT_CLASS(klass)->dispose = my_application_dispose;
}

static void my_application_init(MyApplication* self) {}

MyApplication* my_application_new() {
  // Set the program name to the application ID, which helps various systems
  // like GTK and desktop environments map this running application to its
  // corresponding .desktop file. This ensures better integration by allowing
  // the application to be recognized beyond its binary name.
  g_set_prgname(APPLICATION_ID);

  return MY_APPLICATION(g_object_new(my_application_get_type(),
                                     "application-id", APPLICATION_ID, "flags",
                                     G_APPLICATION_NON_UNIQUE, nullptr));
}
