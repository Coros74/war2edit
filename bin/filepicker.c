/* File picker for War2Edit. Uses POSIX directory entries instead of EFL's
 * async MIME-based file model, so PUD files work even in a portable bundle. */
#include "war2edit.h"
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#define PICKER_KEY "war2edit-file-picker"

typedef struct
{
   Editor *ed;
   Eina_Bool save;
   Evas_Object *window, *box, *list, *path, *name, *status, *submit;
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

static char *
_resolve(Picker *p, const char *path)
{
   if (!path || !path[0]) return NULL;
   if (path[0] == '/') return strdup(path);
   if (path[0] == '~' && (!path[1] || path[1] == '/'))
     {
        const char *home = eina_environment_home_get();
        if (home) return path[1] ? _join(home, path + 2) : strdup(home);
     }
   return _join(p->directory ? p->directory : "/", path);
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
   absolute = realpath(resolved, NULL);
   free(resolved);
   if (!absolute) { _status(p, "Directory does not exist or is inaccessible."); return; }
   count = scandir(absolute, &entries, NULL, alphasort);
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

static Evas_Object *
_row(Evas_Object *parent)
{
   Evas_Object *box = elm_box_add(parent);
   elm_box_horizontal_set(box, EINA_TRUE);
   evas_object_size_hint_weight_set(box, EVAS_HINT_EXPAND, 0);
   evas_object_size_hint_align_set(box, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_pack_end(parent, box);
   evas_object_show(box);
   return box;
}

static Evas_Object *
_button(Evas_Object *row, const char *title, Evas_Smart_Cb cb, Picker *p)
{
   Evas_Object *button = elm_button_add(row);
   elm_object_text_set(button, title);
   evas_object_smart_callback_add(button, "clicked", cb, p);
   elm_box_pack_end(row, button);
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
   elm_box_pack_end(row, entry);
   evas_object_show(entry);
   return entry;
}

Evas_Object *
editor_file_selector_add(Editor *ed, Eina_Bool save)
{
   if (ed->fs) return ed->fs;
   Picker *p = calloc(1, sizeof(*p));
   Evas_Object *row;
   char *directory;
   if (!p) return NULL;
   p->ed = ed; p->save = save;
   p->window = elm_win_add(ed->win, "war2edit-file-dialog", ELM_WIN_DIALOG_BASIC);
   if (!p->window) { free(p); return NULL; }
   elm_win_title_set(p->window, save ? "Save map" : "Open map");
   elm_win_autodel_set(p->window, EINA_TRUE);
   elm_win_modal_set(p->window, EINA_TRUE);
   p->box = elm_box_add(p->window);
   elm_win_resize_object_add(p->window, p->box);
   evas_object_data_set(p->box, PICKER_KEY, p);
   evas_object_event_callback_add(p->box, EVAS_CALLBACK_DEL, _picker_free, p);
   evas_object_size_hint_weight_set(p->box, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(p->box, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_size_hint_min_set(p->box, 600, 360);
   row = _row(p->box);
   _button(row, "Home", _home, p);
   _button(row, "Up", _up, p);
   p->path = _entry(row, "Folder path", _go, p);
   _button(row, "Go", _go, p);
   p->list = elm_list_add(p->box);
   elm_list_mode_set(p->list, ELM_LIST_SCROLL);
   evas_object_size_hint_weight_set(p->list, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(p->list, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_size_hint_min_set(p->list, 300, 160);
   elm_box_pack_end(p->box, p->list);
   evas_object_show(p->list);
   p->status = elm_label_add(p->box);
   elm_box_pack_end(p->box, p->status);
   evas_object_show(p->status);
   row = _row(p->box);
   p->name = _entry(row, "File name or full path", _submit, p);
   _button(row, "Cancel", _cancel, p);
   p->submit = _button(row, save ? "Save" : "Open", _submit, p);
   directory = ed->filename ? ecore_file_dir_get(ed->filename) : NULL;
   _browse(p, directory && ecore_file_is_dir(directory) ? directory : eina_environment_home_get());
   free(directory);
   if (!p->directory) _browse(p, "/");
   ed->fs = p->box;
   evas_object_show(p->box);
   evas_object_resize(p->window, 740, 520);
   evas_object_show(p->window);
   return p->box;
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
             fprintf(stderr, "Picker list %dx%d, item=%p\n", lw, lh, (void *)object);
             if (!object || !target || lw < 80 || lh < 60)
               { free(target); return EINA_FALSE; }
             evas_object_geometry_get(object, &x, &y, &w, &h);
             fprintf(stderr, "Picker item %dx%d at %d,%d, visible=%d\n", w, h, x, y, evas_object_visible_get(object));
             if (!evas_object_visible_get(object) || w <= 0 || h <= 0)
               { free(target); return EINA_FALSE; }
             fprintf(stderr, "Visible file picker row: %s (%dx%d)\n", name, w, h);
             /* Feed a real mouse click to the row on the editor canvas. */
             Evas *canvas = evas_object_evas_get(object);
             unsigned int timestamp = (unsigned int)(ecore_time_get() * 1000);
             evas_event_feed_mouse_in(canvas, timestamp, NULL);
             evas_event_feed_mouse_move(canvas, x + w / 2, y + h / 2, timestamp, NULL);
             evas_event_feed_mouse_down(canvas, 1, EVAS_BUTTON_NONE, timestamp + 1, NULL);
             evas_event_feed_mouse_up(canvas, 1, EVAS_BUTTON_NONE, timestamp + 2, NULL);
             _test_pump();
             char *selected = directory ? strdup(p->directory) : _entry_get(p->name);
             Eina_Bool ok = selected && !strcmp(selected, target);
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
