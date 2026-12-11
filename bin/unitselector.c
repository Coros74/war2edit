/*
 * Copyright (c) 2016 Jean Guyomarc'h
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#include "war2edit.h"
#include <ctype.h>
#include <errno.h>

#define RESOURCE_STEP 2500u
#define RESOURCE_MAX 490000u

typedef struct
{
   Unit layer;
   Pud_Unit unit;
   unsigned int x, y, player;
   uint16_t alter;
   Evas_Object *owners, *amount;
} Unit_Edit;

typedef struct
{
   Editor *ed;
   Evas_Object *status, *first_entry;
   unsigned int count;
   Unit_Edit units[3];
} Unit_Properties;

static void
_dialog_free(void *data, Evas *evas EINA_UNUSED,
             Evas_Object *obj EINA_UNUSED, void *event EINA_UNUSED)
{
   free(data);
}

static void
_dialog_cancel(void *data, Evas_Object *obj EINA_UNUSED,
               void *event EINA_UNUSED)
{
   Editor *ed = data;
   editor_inwin_dismiss(ed);
}

static Eina_Bool
_resource_read(const Unit_Edit *edit, uint16_t *amount)
{
   const char *begin = elm_entry_entry_get(edit->amount);
   while (begin && isspace((unsigned char)*begin)) ++begin;
   if (!begin || !isdigit((unsigned char)*begin)) return EINA_FALSE;

   errno = 0;
   char *end;
   const unsigned long total = strtoul(begin, &end, 10);
   while (isspace((unsigned char)*end)) ++end;
   if (errno == ERANGE || *end || total % RESOURCE_STEP) return EINA_FALSE;

   /* Preserve the exact original amount, even for legacy maps that
    * exceed the usual editor range. New amounts must fit that range. */
   if (total != (unsigned long)edit->alter * RESOURCE_STEP &&
       (total < RESOURCE_STEP || total > RESOURCE_MAX))
     return EINA_FALSE;
   *amount = (uint16_t)(total / RESOURCE_STEP);
   return EINA_TRUE;
}

static void
_dialog_apply(void *data, Evas_Object *obj EINA_UNUSED,
              void *event EINA_UNUSED)
{
   Unit_Properties *props = data;
   Editor *ed = props->ed;
   unsigned int player[3];
   uint16_t alter[3];
   Eina_Bool changed = EINA_FALSE;

   /* Validate all fields before changing any unit. In particular, don't
    * interpret a transient prefix while someone is typing a new amount. */
   for (unsigned int i = 0; i < props->count; ++i)
     {
        const Unit_Edit *edit = &props->units[i];
        alter[i] = edit->alter;
        player[i] = edit->player;
        if (edit->amount && !_resource_read(edit, &alter[i]))
          {
             elm_object_text_set(props->status,
                                 "Enter an amount from 2,500 to 490,000 in steps of 2,500.");
             elm_object_focus_set(edit->amount, EINA_TRUE);
             return;
          }
        if (edit->owners)
          {
             const int selection = elm_radio_value_get(edit->owners);
             if (selection >= PUD_PLAYER_RED && selection <= PUD_PLAYER_YELLOW)
               player[i] = (unsigned int)selection;
          }

        if (alter[i] != edit->alter || player[i] != edit->player)
          changed = EINA_TRUE;
     }

   if (changed)
     {
        snapshot_push(ed);
        for (unsigned int i = 0; i < props->count; ++i)
          {
             const Unit_Edit *edit = &props->units[i];
             const Eina_Bool above = edit->layer == UNIT_ABOVE;
             const Eina_Bool owner_changed = player[i] != edit->player;
             if (!owner_changed && alter[i] == edit->alter) continue;

             const Cell *c = &ed->cells[edit->y][edit->x];
             const unsigned int w = above ? c->spread_x_above : c->spread_x_below;
             const unsigned int h = above ? c->spread_y_above : c->spread_y_below;
             const unsigned int orient = above ? c->orient_above : c->orient_below;
             Pud_Unit unit = edit->unit;
             if (owner_changed)
               {
                  if (pud_side_for_player_get(ed->pud, edit->player) !=
                      pud_side_for_player_get(ed->pud, player[i]))
                    unit = pud_unit_switch_side(unit);
                  editor_unit_unref(ed, edit->x, edit->y, edit->layer);
               }

             /* Keep the entire footprint consistent, not just the anchor. */
             bitmap_unit_set(ed, unit, player[i], orient,
                             edit->x, edit->y, w, h, alter[i]);
             if (owner_changed)
               editor_unit_ref(ed, edit->x, edit->y, edit->layer);
          }

        bitmap_refresh(ed, NULL);
        editor_changed(ed);
        snapshot_push_done(ed);
     }
   editor_inwin_dismiss(ed);
}

static void
_dialog_key(void *data, Evas *evas EINA_UNUSED,
            Evas_Object *obj EINA_UNUSED, void *event)
{
   Evas_Event_Key_Down *ev = event;
   if (!strcmp(ev->keyname, "Escape"))
     _dialog_cancel(data, NULL, NULL);
}

static void
_pack(Evas_Object *box, Evas_Object *obj)
{
   evas_object_size_hint_weight_set(obj, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(obj, EVAS_HINT_FILL, 0.5);
   elm_box_pack_end(box, obj);
   evas_object_show(obj);
}

static Evas_Object *
_box_add(Evas_Object *parent)
{
   Evas_Object *box = elm_box_add(parent);
   elm_box_padding_set(box, 8, 6);
   return box;
}

static void
_owners_add(Evas_Object *box, Unit_Edit *edit)
{
   static const char *const names[] = {
      STR_PLAYER_1, STR_PLAYER_2, STR_PLAYER_3, STR_PLAYER_4,
      STR_PLAYER_5, STR_PLAYER_6, STR_PLAYER_7, STR_PLAYER_8
   };
   Evas_Object *table = elm_table_add(box);
   _pack(box, table);

   for (unsigned int player = PUD_PLAYER_RED; player <= PUD_PLAYER_YELLOW; ++player)
     {
        Evas_Object *radio = elm_radio_add(table);
        elm_radio_state_value_set(radio, player);
        evas_object_size_hint_weight_set(radio, EVAS_HINT_EXPAND, 0.0);
        evas_object_size_hint_align_set(radio, EVAS_HINT_FILL, 0.5);
        elm_object_text_set(radio, names[player]);
        elm_table_pack(table, radio, player % 4, player / 4, 1, 1);
        evas_object_show(radio);
        if (edit->owners) elm_radio_group_add(radio, edit->owners);
        else
          {
             edit->owners = radio;
             evas_object_name_set(radio, edit->layer == UNIT_ABOVE ?
                                  "war2edit.unitprops.owner.above" : "war2edit.unitprops.owner.below");
          }
     }
   elm_radio_value_set(edit->owners, edit->player);
}

static void
_unit_add(Unit_Properties *props, Evas_Object *parent,
          const Cell *cell, unsigned int x, unsigned int y, Unit layer)
{
   Unit_Edit *edit = &props->units[props->count++];
   Evas_Object *frame = elm_frame_add(parent);
   Evas_Object *box = _box_add(frame);
   Evas_Object *summary = elm_label_add(box);
   char text[256];
   const char *layer_name = layer == UNIT_ABOVE ? "Top layer" :
                            layer == UNIT_BELOW ? "Bottom layer" : "Start location";

   edit->layer = layer;
   edit->x = x;
   edit->y = y;
   cell_unit_get(cell, layer, &edit->unit, &edit->player);
   edit->alter = layer == UNIT_ABOVE ? cell->alter_above :
                 layer == UNIT_BELOW ? cell->alter_below : 0;

   snprintf(text, sizeof(text), "%s: %s", layer_name, pud_unit_to_string(edit->unit, PUD_TRUE));
   elm_object_text_set(frame, text);
   elm_object_content_set(frame, box);
   evas_object_show(box);
   _pack(parent, frame);

   snprintf(text, sizeof(text), "Coordinates: X=%u, Y=%u", x, y);
   elm_object_text_set(summary, text);
   _pack(box, summary);

   if (layer == UNIT_BELOW &&
       (edit->unit == PUD_UNIT_GOLD_MINE || edit->unit == PUD_UNIT_OIL_PATCH ||
        edit->unit == PUD_UNIT_HUMAN_OIL_WELL || edit->unit == PUD_UNIT_ORC_OIL_WELL))
     {
        Evas_Object *label = elm_label_add(box);
        elm_object_text_set(label, "Natural resources (increments of 2,500)");
        _pack(box, label);

        edit->amount = elm_entry_add(box);
        elm_entry_single_line_set(edit->amount, EINA_TRUE);
        elm_entry_scrollable_set(edit->amount, EINA_TRUE);
        elm_entry_editable_set(edit->amount, EINA_TRUE);
        evas_object_name_set(edit->amount, "war2edit.unitprops.amount");
        snprintf(text, sizeof(text), "%u", (unsigned int)edit->alter * RESOURCE_STEP);
        elm_entry_entry_set(edit->amount, text);
        evas_object_smart_callback_add(edit->amount, "activated", _dialog_apply, props);
        evas_object_event_callback_add(edit->amount, EVAS_CALLBACK_KEY_DOWN, _dialog_key, props->ed);
        _pack(box, edit->amount);
        if (!props->first_entry) props->first_entry = edit->amount;
     }

   if (layer != UNIT_START_LOCATION && edit->player <= PUD_PLAYER_YELLOW &&
       edit->unit != PUD_UNIT_GOLD_MINE && edit->unit != PUD_UNIT_OIL_PATCH &&
       edit->unit != PUD_UNIT_CRITTER && edit->unit != PUD_UNIT_CIRCLE_OF_POWER &&
       edit->unit != PUD_UNIT_DARK_PORTAL)
     _owners_add(box, edit);
}

void
unitselector_show(Editor *ed, unsigned int x, unsigned int y)
{
   if (ed->inwin || ed->fs || x >= ed->pud->map_w || y >= ed->pud->map_h)
     return;

   unsigned int bx = x, by = y, ax = x, ay = y;
   const Cell *below = cell_anchor_pos_get(ed->cells, x, y, &bx, &by, EINA_TRUE);
   const Cell *above = cell_anchor_pos_get(ed->cells, x, y, &ax, &ay, EINA_FALSE);
   const Cell *cell = &ed->cells[y][x];
   if (!below && !above && cell->start_location == CELL_NOT_START_LOCATION)
     return;

   Unit_Properties *props = calloc(1, sizeof(*props));
   if (!props) return;
   Evas_Object *dialog = editor_inwin_add(ed);
   if (!dialog) { free(props); return; }

   props->ed = ed;
   elm_win_title_set(dialog, "Unit Properties");
   evas_object_event_callback_add(dialog, EVAS_CALLBACK_FREE, _dialog_free, props);
   evas_object_event_callback_add(dialog, EVAS_CALLBACK_KEY_DOWN, _dialog_key, ed);

   Evas_Object *box = _box_add(dialog);
   evas_object_size_hint_weight_set(box, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(box, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_show(box);
   if (below && below->unit_below != PUD_UNIT_NONE) _unit_add(props, box, below, bx, by, UNIT_BELOW);
   if (above && above->unit_above != PUD_UNIT_NONE) _unit_add(props, box, above, ax, ay, UNIT_ABOVE);
   if (cell->start_location != CELL_NOT_START_LOCATION) _unit_add(props, box, cell, x, y, UNIT_START_LOCATION);

   props->status = elm_label_add(box);
   evas_object_name_set(props->status, "war2edit.unitprops.status");
   _pack(box, props->status);

   Evas_Object *buttons = _box_add(box);
   elm_box_horizontal_set(buttons, EINA_TRUE);
   elm_box_homogeneous_set(buttons, EINA_TRUE);
   _pack(box, buttons);

   Evas_Object *cancel = elm_button_add(buttons);
   elm_object_text_set(cancel, "Cancel");
   evas_object_name_set(cancel, "war2edit.unitprops.cancel");
   evas_object_smart_callback_add(cancel, "clicked", _dialog_cancel, ed);
   _pack(buttons, cancel);

   Evas_Object *ok = elm_button_add(buttons);
   elm_object_text_set(ok, "OK");
   evas_object_name_set(ok, "war2edit.unitprops.ok");
   evas_object_smart_callback_add(ok, "clicked", _dialog_apply, props);
   _pack(buttons, ok);

   editor_inwin_set(ed, box, "minimal", NULL, NULL, NULL, NULL);
   elm_object_focus_set(props->first_entry ? props->first_entry : ok, EINA_TRUE);
   if (props->first_entry) elm_entry_select_all(props->first_entry);
}
