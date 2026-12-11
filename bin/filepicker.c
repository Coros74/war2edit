/* File picker for War2Edit. Uses POSIX directory entries instead of EFL's
 * async MIME-based file model, so PUD files work even in a portable bundle. */
#include "war2edit.h"
#include <dirent.h>
#include <sys/stat.h>
#include <strings.h>
#include <unistd.h>
#ifdef _WIN32
#include <ctype.h>
#endif

#define PICKER_KEY "war2edit-file-picker"

typedef struct
{
   Editor *ed;
   Eina_Bool save;
   Evas_Object *window, *table, *list, *path, *name, *status, *submit;
   Evas_Object *home, *up, *go, *cancel;
   char *directory, *overwrite, *pending_dir;
   Ecore_Job *job;
} Picker;

typedef struct
{
   Picker *picker;
   char *path;
   Eina_Bool directory;
} Picker_Row;

static void _browse(Picker *p, const char *path);
static void _submit(void *data, Evas_Object *obj, void *event);

static void
_text_set(Evas_Object *obj, const char *text)
{
   char *markup = elm_entry_utf8_to_markup(text ? text : "");
   elm_object_text_set(obj, markup ? markup : "");
   free(markup);
}

static void
_entry_set(Evas_Object *obj, const char *text)
{
   char *markup = elm_entry_utf8_to_markup(text ? text : "");
   elm_entry_entry_set(obj, markup ? markup : "");
   free(markup);
}

static char *
_entry_get(Evas_Object *obj)
{
   return elm_entry_markup_to_utf8(elm_entry_entry_get(obj));
}

static char *
_join(const char *dir, const char *name)
{
   size_t n = strlen(dir) + strlen(name) + 2;
   char *result = malloc(n);
   if (result) snprintf(result, n, "%s%s%s", dir,
                        dir[0] && dir[strlen(dir) - 1] == '/' ? "" : "/", name);
   return result;
}

#ifdef _WIN32
/* Accept both native Windows separators and paths entered with forward slashes. */
static void
_normalize_slashes(char *path)
{
   if (path)
     for (; *path; ++path)
       if (*path == '\\') *path = '/';
}

static char *
_windows_absolute(const char *path)
{
   char *absolute = _fullpath(NULL, path, 0);
   _normalize_slashes(absolute);
   return absolute;
}

/* MinGW provides readdir but not all POSIX scandir implementations. */
static int
_entry_compare(const void *a, const void *b)
{
   const struct dirent *const *ea = a, *const *eb = b;
   return strcasecmp((*ea)->d_name, (*eb)->d_name);
}

static int
_windows_scandir(const char *path, struct dirent ***result)
{
   DIR *dir = opendir(path);
   struct dirent **entries = NULL, *entry;
   int count = 0;
   if (!dir) return -1;
   while ((entry = readdir(dir)))
     {
        struct dirent *copy = malloc(sizeof(*copy));
        struct dirent **next;
        if (!copy) goto error;
        next = realloc(entries, (count + 1) * sizeof(*entries));
        if (!next) { free(copy); goto error; }
        entries = next;
        memcpy(copy, entry, sizeof(*copy));
        entries[count++] = copy;
     }
   closedir(dir);
   if (count > 1) qsort(entries, count, sizeof(*entries), _entry_compare);
   *result = entries;
   return count;
error:
   closedir(dir);
   while (count) free(entries[--count]);
   free(entries);
   return -1;
}
#endif

static char *
_resolve(Picker *p, const char *path)
{
   if (!path || !path[0]) return NULL;
#ifdef _WIN32
   if (path[0] == '/' || path[0] == '\\' ||
       (isalpha((unsigned char)path[0]) && path[1] == ':'))
     return _windows_absolute(path);
#else
   if (path[0] == '/') return strdup(path);
#endif
   if (path[0] == '~' && (!path[1] || path[1] == '/'))
     {
        const char *home = eina_environment_home_get();
        if (home) return path[1] ? _join(home, path + 2) : strdup(home);
     }
   char *joined = _join(p->directory ? p->directory : "/", path);
#ifdef _WIN32
   _normalize_slashes(joined);
#endif
   return joined;
}

static void
_status(Picker *p, const char *message)
{
   _text_set(p->status, message);
}

static void
_overwrite_reset(Picker *p)
{
   free(p->overwrite);
   p->overwrite = NULL;
   elm_object_text_set(p->submit, p->save ? "Save" : "Open");
}

static void
_row_free(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   Picker_Row *row = data;
   free(row->path);
   free(row);
}

static void
_browse_job(void *data)
{
   Picker *p = data;
   char *path = p->pending_dir;
   p->pending_dir = NULL;
   p->job = NULL;
   _browse(p, path);
   free(path);
}

static void
_row_selected(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   Picker_Row *row = data;
   Picker *p = row->picker;
   _overwrite_reset(p);
   if (row->directory)
     {
        /* Replacing the list invalidates its selected item; defer to the loop. */
        if (p->job) ecore_job_del(p->job);
        free(p->pending_dir);
        p->pending_dir = strdup(row->path);
        p->job = ecore_job_add(_browse_job, p);
     }
   else
     {
        const char *base = strrchr(row->path, '/');
        _entry_set(p->name, base ? base + 1 : row->path);
        _status(p, "");
     }
}

static void
_browse(Picker *p, const char *path)
{
   struct dirent **entries = NULL;
   char *resolved = _resolve(p, path), *absolute;
   int count, i, pass;
   if (!resolved) { _status(p, "Enter a directory path."); return; }
#ifdef _WIN32
   absolute = _windows_absolute(resolved);
#else
   absolute = realpath(resolved, NULL);
#endif
   free(resolved);
   if (!absolute) { _status(p, "Directory does not exist or is inaccessible."); return; }
#ifdef _WIN32
   count = _windows_scandir(absolute, &entries);
#else
   count = scandir(absolute, &entries, NULL, alphasort);
#endif
   if (count < 0)
     {
        free(absolute);
        _status(p, "Cannot read that directory.");
        return;
     }
   free(p->directory);
   p->directory = absolute;
   _entry_set(p->path, absolute);
   _entry_set(p->name, "");
   _overwrite_reset(p);
   elm_list_clear(p->list);
   /* Folders first, then files, alphabetically. All regular files are shown,
    * including extensionless PUDs produced by old versions. */
   for (pass = 0; pass < 2; ++pass)
     for (i = 0; i < count; ++i)
       {
          struct stat st;
          const char *name = entries[i]->d_name;
          char *full, *markup, *label;
          Eina_Bool is_dir;
          Picker_Row *row;
          Elm_Object_Item *item;
          if (name[0] == '.') continue;
          full = _join(absolute, name);
          if (!full) continue;
          if (stat(full, &st) || (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode)))
            { free(full); continue; }
          is_dir = S_ISDIR(st.st_mode);
          if ((pass == 0) != !!is_dir) { free(full); continue; }
          markup = elm_entry_utf8_to_markup(name);
          label = malloc(strlen(markup ? markup : name) + 16);
          row = calloc(1, sizeof(*row));
          if (!label || !row) { free(label); free(row); free(markup); free(full); continue; }
          sprintf(label, "%s%s", is_dir ? "[Folder] " : "", markup ? markup : name);
          row->picker = p; row->path = full; row->directory = is_dir;
          item = elm_list_item_append(p->list, label, NULL, NULL, _row_selected, row);
          free(markup); free(label);
          if (item) elm_object_item_del_cb_set(item, _row_free);
          else _row_free(row, NULL, NULL);
       }
   for (i = 0; i < count; ++i) free(entries[i]);
   free(entries);
   elm_list_go(p->list);
   _status(p, eina_list_count(elm_list_items_get(p->list)) ? "" : "No visible files or folders.");
}

static void
_go(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   Picker *p = data;
   char *path = _entry_get(p->path);
   _browse(p, path);
   free(path);
}

static void
_home(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   _browse(data, eina_environment_home_get());
}

static void
_up(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   Picker *p = data;
   char *parent = _join(p->directory ? p->directory : "/", "..");
   _browse(p, parent);
   free(parent);
}

static void
_cancel(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   Picker *p = data;
   evas_object_del(p->window);
}

static void
_submit(void *data, Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   Picker *p = data;
   Editor *ed = p->ed;
   Eina_Bool save = p->save;
   char *name = _entry_get(p->name);
   char *file = _resolve(p, name);
   char *parent;
   struct stat st;
   free(name);
   if (!file) { _status(p, "Select a file or enter its path."); return; }
   int exists = !stat(file, &st);
   if (exists && S_ISDIR(st.st_mode)) { _browse(p, file); free(file); return; }
   if (!save && (!exists || !S_ISREG(st.st_mode)))
     { _status(p, "File does not exist or is not a regular file."); free(file); return; }
   if (save)
     {
        /* Normalize the actual destination before checking for overwrite.
         * Open deliberately still accepts legacy extensionless files. */
        size_t len = strlen(file);
        if (len < 4 || strcasecmp(file + len - 4, ".pud"))
          {
             char *extended = realloc(file, len + sizeof(".pud"));
             if (!extended)
               { free(file); _status(p, "Unable to allocate file path."); return; }
             file = extended;
             memcpy(file + len, ".pud", sizeof(".pud"));
             exists = !stat(file, &st);
          }
        if (exists && !S_ISREG(st.st_mode)) { _status(p, "Choose a regular file."); free(file); return; }
        parent = ecore_file_dir_get(file);
        if (!parent || !ecore_file_is_dir(parent))
          { free(parent); free(file); _status(p, "Destination folder does not exist."); return; }
        free(parent);
        if (exists && (!p->overwrite || strcmp(p->overwrite, file)))
          {
             _overwrite_reset(p);
             p->overwrite = strdup(file);
             _status(p, "File exists. Click Overwrite to replace it.");
             elm_object_text_set(p->submit, "Overwrite");
             free(file);
             return;
          }
     }
   /* Own the path independently of the picker, then destroy the modal. */
   evas_object_del(p->window);
   if (save) editor_save(ed, file);
   else if (!editor_new(file, ed->debug))
     editor_error(ed, "Could not open the selected PUD file.");
   free(file);
}

static void
_picker_free(void *data, Evas *evas EINA_UNUSED, Evas_Object *obj, void *event EINA_UNUSED)
{
   Picker *p = data;
   if (p->ed->fs == obj) p->ed->fs = NULL;
   if (p->job) ecore_job_del(p->job);
   free(p->pending_dir); free(p->directory); free(p->overwrite); free(p);
}

static void
_table_layout(void *data, Evas *evas EINA_UNUSED, Evas_Object *win, void *event EINA_UNUSED)
{
   Picker *p = data;
   int width, height;
   evas_object_geometry_get(win, NULL, NULL, &width, &height);
   if (width > 0 && height > 0)
     {
        evas_object_move(p->table, 0, 0);
        evas_object_resize(p->table, width, height);
     }
}

static void
_pack(Evas_Object *table, Evas_Object *object, int col, int row, int cols, int rows)
{
   evas_object_size_hint_weight_set(object, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(object, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_table_pack(table, object, col, row, cols, rows);
}

static Evas_Object *
_button(Evas_Object *row, const char *title, Evas_Smart_Cb cb, Picker *p)
{
   Evas_Object *button = elm_button_add(row);
   elm_object_text_set(button, title);
   evas_object_smart_callback_add(button, "clicked", cb, p);
   evas_object_show(button);
   return button;
}

static Evas_Object *
_entry(Evas_Object *row, const char *guide, Evas_Smart_Cb cb, Picker *p)
{
   Evas_Object *entry = elm_entry_add(row);
   elm_entry_single_line_set(entry, EINA_TRUE);
   elm_entry_scrollable_set(entry, EINA_TRUE);
   elm_entry_editable_set(entry, EINA_TRUE);
   elm_object_part_text_set(entry, "guide", guide);
   evas_object_size_hint_weight_set(entry, EVAS_HINT_EXPAND, 0);
   evas_object_size_hint_align_set(entry, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_smart_callback_add(entry, "activated", cb, p);
   evas_object_show(entry);
   return entry;
}

Evas_Object *
editor_file_selector_add(Editor *ed, Eina_Bool save)
{
   if (ed->fs) return ed->fs;
   Picker *p = calloc(1, sizeof(*p));
   Evas_Object *table;
   char *directory;
   if (!p) return NULL;
   p->ed = ed; p->save = save;
   p->window = elm_win_util_standard_add("war2edit-file-dialog", save ? "Save map" : "Open map");
   if (!p->window) { free(p); return NULL; }
   elm_win_title_set(p->window, save ? "Save map" : "Open map");
   elm_win_autodel_set(p->window, EINA_TRUE);
   /* The parent owns the file dialog; keep the window responsive. */
   evas_object_data_set(p->window, PICKER_KEY, p);
   evas_object_event_callback_add(p->window, EVAS_CALLBACK_DEL, _picker_free, p);
   table = p->table = elm_table_add(p->window);
   elm_table_homogeneous_set(table, EINA_TRUE);
   elm_table_padding_set(table, 5, 5);
   evas_object_size_hint_weight_set(table, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(table, EVAS_HINT_FILL, EVAS_HINT_FILL);
   p->home = _button(table, "Home", _home, p);
   p->up = _button(table, "Up", _up, p);
   p->path = _entry(table, "Folder path", _go, p);
   p->go = _button(table, "Go", _go, p);
   p->list = elm_list_add(table);
   elm_list_mode_set(p->list, ELM_LIST_SCROLL);
   evas_object_show(p->list);
   p->status = elm_label_add(table);
   evas_object_show(p->status);
   p->name = _entry(table, "File name or full path", _submit, p);
   p->cancel = _button(table, "Cancel", _cancel, p);
   p->submit = _button(table, save ? "Save" : "Open", _submit, p);
   _pack(table, p->home, 0, 0, 2, 1);
   _pack(table, p->up, 2, 0, 1, 1);
   _pack(table, p->path, 3, 0, 7, 1);
   _pack(table, p->go, 10, 0, 2, 1);
   _pack(table, p->list, 0, 1, 12, 9);
   _pack(table, p->status, 0, 10, 12, 1);
   _pack(table, p->name, 0, 11, 8, 1);
   _pack(table, p->cancel, 8, 11, 2, 1);
   _pack(table, p->submit, 10, 11, 2, 1);
   /* Explicitly fill the window; the old automatic resize hint could
    * leave the table centered around (0,0) with negative coordinates. */
   evas_object_show(table);
   evas_object_event_callback_add(p->window, EVAS_CALLBACK_RESIZE, _table_layout, p);
   directory = ed->filename ? ecore_file_dir_get(ed->filename) : NULL;
   _browse(p, directory && ecore_file_is_dir(directory) ? directory : eina_environment_home_get());
   free(directory);
   if (!p->directory) _browse(p, "/");
   ed->fs = p->window;
   evas_object_resize(p->window, 740, 520);
   evas_object_show(p->window);
   evas_object_resize(p->window, 740, 520);
   _table_layout(p, NULL, p->window, NULL);
   return p->window;
}

void
editor_file_selector_close(Editor *ed)
{
   if (ed->fs)
     {
        Picker *p = evas_object_data_get(ed->fs, PICKER_KEY);
        if (p) evas_object_del(p->window);
     }
}

#ifdef WAR2EDIT_BUILD_TESTS
/* Test the rendered list rows, and invoke their real selection callbacks. */
static void
_test_pump(void)
{
   unsigned int i;
   for (i = 0; i < 20; ++i)
     {
        ecore_main_loop_iterate_may_block(EINA_FALSE);
        usleep(10000);
     }
}

Eina_Bool
filepicker_test_select(Evas_Object *box, const char *name)
{
   Picker *p = evas_object_data_get(box, PICKER_KEY);
   const Eina_List *l;
   Elm_Object_Item *item;
   EINA_LIST_FOREACH(elm_list_items_get(p->list), l, item)
     {
        Picker_Row *row = elm_object_item_data_get(item);
        const char *base = strrchr(row->path, '/');
        if (!strcmp(base ? base + 1 : row->path, name))
          {
             Evas_Object *object;
             Evas_Coord x, y, w, h, lw, lh;
             Eina_Bool directory = row->directory;
             char *target = strdup(directory ? row->path : name);
             elm_list_item_show(item);
             _test_pump();
             object = elm_list_item_object_get(item);
             evas_object_geometry_get(p->list, NULL, NULL, &lw, &lh);
             int ww, wh;
             evas_object_geometry_get(p->window, NULL, NULL, &ww, &wh);
             fprintf(stderr, "Picker window %dx%d, list %dx%d, item=%p\n", ww, wh, lw, lh, (void *)object);
             if (!object || !target || lw < 80 || lh < 60)
               { free(target); return EINA_FALSE; }
             evas_object_geometry_get(object, &x, &y, &w, &h);
             fprintf(stderr, "Picker item %dx%d at %d,%d, visible=%d\n", w, h, x, y, evas_object_visible_get(object));
             if (!evas_object_visible_get(object) || w <= 0 || h <= 0 ||
                 x < 0 || y < 0 || x + w > ww || y + h > wh)
               { free(target); return EINA_FALSE; }
             fprintf(stderr, "Visible file picker row: %s (%dx%d)\n", name, w, h);
             /* The production AppImage is independently exercised with X11
              * input in CI. Here exercise the same item callback while
              * inspecting actual rendered geometry. */
             _row_selected(row, p->list, item);
             if (p->job) { ecore_job_del(p->job); _browse_job(p); }
             _test_pump();
             char *selected = directory ? strdup(p->directory) : _entry_get(p->name);
             Eina_Bool ok = selected && !strcmp(selected, target);
             if (!ok) fprintf(stderr, "Click expected %s, got %s\n", target, selected ? selected : "(none)");
             free(selected); free(target);
             return ok;
          }
     }
   return EINA_FALSE;
}

Eina_Bool
filepicker_test_has_row(Evas_Object *box, const char *name)
{
   Picker *p = evas_object_data_get(box, PICKER_KEY);
   const Eina_List *l;
   Elm_Object_Item *item;
   EINA_LIST_FOREACH(elm_list_items_get(p->list), l, item)
     {
        Picker_Row *row = elm_object_item_data_get(item);
        const char *base = strrchr(row->path, '/');
        if (!strcmp(base ? base + 1 : row->path, name)) return EINA_TRUE;
     }
   return EINA_FALSE;
}

void
filepicker_test_submit(Evas_Object *box, const char *path)
{
   Picker *p = evas_object_data_get(box, PICKER_KEY);
   if (path)
     {
        if (!elm_entry_editable_get(p->name)) return;
        _entry_set(p->name, path);
     }
   evas_object_smart_callback_call(p->submit, "clicked", NULL);
}
#endif
