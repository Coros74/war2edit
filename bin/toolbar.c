/*
 * Copyright (c) 2015-2016 Jean Guyomarc'h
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

#define TB_ICON_SIZE 18

typedef enum
{
   SEG_TINT   = 0,
   SEG_SPREAD = 1,
   SEG_RADIUS = 2,
   SEG_ACTION = 3,
} Seg;


/* Shortcuts, to index an array */
enum
{
   SN, SC, SS, /* spreads */
   RS, RM, RB, /* radius */
   TL, TD, /* tints */
   AS, AW, AN, AC, AT, AR, AH, AO /* actions */
};

/* Used to avoid to manage dynamic memory allocation for every single
 * toolbar subitem. 16bits to occupy less memory, and because
 * Editor_Sel will never overflow 16 bits. */
static const uint16_t _selections[] = {
   [SN] = EDITOR_SEL_SPREAD_NORMAL,
   [SC] = EDITOR_SEL_SPREAD_CIRCLE,
   [SS] = EDITOR_SEL_SPREAD_SPECIAL,

   [RS] = EDITOR_SEL_RADIUS_SMALL,
   [RM] = EDITOR_SEL_RADIUS_MEDIUM,
   [RB] = EDITOR_SEL_RADIUS_BIG,

   [TL] = EDITOR_SEL_TINT_LIGHT,
   [TD] = EDITOR_SEL_TINT_DARK,

   [AS] = EDITOR_SEL_ACTION_SELECTION,
   [AW] = EDITOR_SEL_ACTION_WATER,
   [AN] = EDITOR_SEL_ACTION_GROUND,
   [AC] = EDITOR_SEL_ACTION_GRASS,
   [AT] = EDITOR_SEL_ACTION_TREES,
   [AR] = EDITOR_SEL_ACTION_ROCKS,
   [AH] = EDITOR_SEL_ACTION_HUMAN_WALLS,
   [AO] = EDITOR_SEL_ACTION_ORC_WALLS
};



Elm_Object_Item *
toolbar_item_at(Evas_Object *bar, unsigned int index)
{
   Elm_Object_Item *item = elm_toolbar_first_item_get(bar);
   while (item && index--) item = elm_toolbar_item_next_get(item);
   return item;
}

static void
_enable_all_segments(Editor *ed)
{
   unsigned int i, c, j;
   Elm_Object_Item *eoi;

   for (i = 0; i < EINA_C_ARRAY_LENGTH(ed->segs); i++)
     {
        if (elm_object_disabled_get(ed->segs[i]))
          elm_object_disabled_set(ed->segs[i], EINA_FALSE);
        c = (unsigned int)elm_toolbar_items_count(ed->segs[i]);
        for (j = 0; j < c; j++)
          {
             eoi = toolbar_item_at(ed->segs[i], j);
             if (elm_object_item_disabled_get(eoi))
               elm_object_item_disabled_set(eoi, EINA_FALSE);
          }
     }
}

static inline void
_subitem_disable(const Editor *ed,
                 Seg           segment,
                 unsigned int  item)
{
   Elm_Object_Item *eoi;
   eoi = toolbar_item_at(ed->segs[segment], item);
   elm_object_item_disabled_set(eoi, EINA_TRUE);
}


static void _toolbar_visual_sync(void *data, Evas_Object *bar, void *event);

/* Keep the visual selection in sync when a terrain type restricts a mode. */
static void
_option_force(Editor *ed, Seg group, unsigned int index, Editor_Sel value)
{
   editor_tb_sel_set(ed, value);
   elm_toolbar_item_selected_set(toolbar_item_at(ed->segs[group], index), EINA_TRUE);
}

/*============================================================================*
 *                                  Callbacks                                 *
 *============================================================================*/

static void
_seg_changed_cb(void        *data,
                Evas_Object *obj,
                void        *info EINA_UNUSED)
{
   Editor *const ed = evas_object_data_get(obj, "editor");
   Editor_Sel sel = *((const uint16_t *)data);
   if (ed->toolbar_initializing || !ed->pud) return;

   ed->toolbar_initializing = EINA_TRUE;
   editor_tb_sel_set(ed, sel);

   _enable_all_segments(ed);

   bitmap_cursor_visibility_set(ed, EINA_TRUE);
   bitmap_cursor_size_set(ed, 1, 1);

   switch (editor_sel_action_get(ed))
     {
      case EDITOR_SEL_ACTION_SELECTION:
         bitmap_cursor_visibility_set(ed, EINA_FALSE);
         break;

      case EDITOR_SEL_ACTION_ORC_WALLS:
      case EDITOR_SEL_ACTION_HUMAN_WALLS:
         _option_force(ed, SEG_RADIUS, 0, EDITOR_SEL_RADIUS_SMALL);
         _option_force(ed, SEG_SPREAD, 0, EDITOR_SEL_SPREAD_NORMAL);
         elm_object_disabled_set(ed->segs[SEG_RADIUS], EINA_TRUE);
         elm_object_disabled_set(ed->segs[SEG_SPREAD], EINA_TRUE);
         /* Fall through */

      case EDITOR_SEL_ACTION_TREES:
      case EDITOR_SEL_ACTION_ROCKS:
         _option_force(ed, SEG_TINT, 0, EDITOR_SEL_TINT_LIGHT);
         elm_object_disabled_set(ed->segs[SEG_TINT], EINA_TRUE);
         /* Fall through */

      case EDITOR_SEL_ACTION_WATER:
         if (editor_sel_spread_get(ed) == EDITOR_SEL_SPREAD_SPECIAL)
           _option_force(ed, SEG_SPREAD, 0, EDITOR_SEL_SPREAD_NORMAL);
         _subitem_disable(ed, SEG_SPREAD, 2);
         break;

      default:
        bitmap_cursor_visibility_set(ed, EINA_TRUE);
        bitmap_cursor_size_set(ed, 1, 1);
        break;
     }

   /* Enabling/disabling a native toolbar can change its internal selection.
    * The editor's actual brush settings are authoritative, not focus. */
   const Editor_Sel radius = editor_sel_radius_get(ed);
   const Editor_Sel spread = editor_sel_spread_get(ed);
   const Editor_Sel tint = editor_sel_tint_get(ed);
   elm_toolbar_item_selected_set(toolbar_item_at(ed->segs[SEG_RADIUS],
       radius == EDITOR_SEL_RADIUS_BIG ? 2 : radius == EDITOR_SEL_RADIUS_MEDIUM ? 1 : 0), EINA_TRUE);
   elm_toolbar_item_selected_set(toolbar_item_at(ed->segs[SEG_SPREAD],
       spread == EDITOR_SEL_SPREAD_SPECIAL ? 2 : spread == EDITOR_SEL_SPREAD_CIRCLE ? 1 : 0), EINA_TRUE);
   elm_toolbar_item_selected_set(toolbar_item_at(ed->segs[SEG_TINT],
       tint == EDITOR_SEL_TINT_DARK ? 1 : 0), EINA_TRUE);
   ed->toolbar_initializing = EINA_FALSE;
   for (unsigned int i = 0; i < EINA_C_ARRAY_LENGTH(ed->segs); ++i)
     _toolbar_visual_sync(NULL, ed->segs[i], NULL);

   /* Safely unset the unit selection */
   menu_unit_selection_reset(ed);
}

/*============================================================================*
 *                                 Private API                                *
 *============================================================================*/

/* The horizontal Elementary theme uses the same background and underline
 * for focus and selection. Restore the true selection after focus changes,
 * even if the item was already selected (selected_set alone is a no-op). */
static void
_toolbar_visual_sync(void *data EINA_UNUSED, Evas_Object *bar, void *event EINA_UNUSED)
{
   Elm_Object_Item *item;
   Eina_Bool selectable = elm_toolbar_select_mode_get(bar) != ELM_OBJECT_SELECT_MODE_NONE;
   for (item = elm_toolbar_first_item_get(bar); item; item = elm_toolbar_item_next_get(item))
     {
        Eina_Bool selected = selectable && elm_toolbar_item_selected_get(item);
        if (!selectable && elm_toolbar_item_selected_get(item))
          elm_toolbar_item_selected_set(item, EINA_FALSE);
        if (!elm_object_item_disabled_get(item))
          elm_object_item_signal_emit(item, selected ? "elm,state,selected" :
                                       "elm,state,unselected", "elm");
     }
}

Evas_Object *
toolbar_group_add(Editor *ed, Evas_Object *row, Eina_Bool selection)
{
   Evas_Object *bar = elm_toolbar_add(row);
   elm_object_style_set(bar, "item_horizontal");
   elm_toolbar_icon_size_set(bar, TB_ICON_SIZE);
   elm_toolbar_homogeneous_set(bar, EINA_FALSE);
   elm_toolbar_align_set(bar, 0.0);
   elm_toolbar_shrink_mode_set(bar, ELM_TOOLBAR_SHRINK_NONE);
   elm_toolbar_select_mode_set(bar, selection ? ELM_OBJECT_SELECT_MODE_ALWAYS :
                                               ELM_OBJECT_SELECT_MODE_NONE);
   evas_object_data_set(bar, "editor", ed);
   evas_object_smart_callback_add(bar, "item,focused", _toolbar_visual_sync, NULL);
   evas_object_smart_callback_add(bar, "item,unfocused", _toolbar_visual_sync, NULL);
   evas_object_smart_callback_add(bar, "selected", _toolbar_visual_sync, NULL);
   /* Center the toolbar at its natural height, matching the headings.
    * A stretched toolbar still places its items at its top edge. */
   evas_object_size_hint_weight_set(bar, 0.0, 0.0);
   evas_object_size_hint_align_set(bar, EVAS_HINT_FILL, 0.5);
   elm_box_pack_end(row, bar);
   evas_object_show(bar);
   return bar;
}

static Elm_Object_Item *
_segment_item_add(Evas_Object *bar, const char *img, const char *label,
                  const char *tooltip, unsigned int val)
{
   Elm_Object_Item *item = elm_toolbar_item_append(bar, img, label,
                                                  _seg_changed_cb, &_selections[val]);
   elm_object_item_tooltip_text_set(item, tooltip);
   return item;
}

/*============================================================================*
 *                                 Public API                                 *
 *============================================================================*/

/* Native, horizontally scrollable rows prevent clipping on smaller displays. */
Evas_Object *
toolbar_row_add(Editor *ed, const char *part)
{
   Evas_Object *scroll = elm_scroller_add(ed->lay);
   Evas_Object *row = elm_box_add(scroll);
   elm_object_style_set(scroll, "no_inset_shadow");
   elm_scroller_policy_set(scroll, ELM_SCROLLER_POLICY_AUTO,
                          ELM_SCROLLER_POLICY_OFF);
   elm_scroller_bounce_set(scroll, EINA_FALSE, EINA_FALSE);
   elm_scroller_content_min_limit(scroll, EINA_FALSE, EINA_TRUE);
   evas_object_size_hint_weight_set(scroll, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(scroll, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_horizontal_set(row, EINA_TRUE);
   elm_box_padding_set(row, 5, 0);
   elm_box_align_set(row, 0.0, 0.5);
   evas_object_size_hint_weight_set(row, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(row, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_object_content_set(scroll, row);
   evas_object_show(row);
   elm_layout_content_set(ed->lay, part, scroll);
   evas_object_show(scroll);
   return row;
}

void
toolbar_heading_add(Evas_Object *row, const char *label)
{
   Eina_List *children = elm_box_children_get(row);
   if (children)
     {
        Evas_Object *separator = elm_separator_add(row);
        elm_separator_horizontal_set(separator, EINA_FALSE);
        evas_object_size_hint_weight_set(separator, 0.0, EVAS_HINT_EXPAND);
        evas_object_size_hint_align_set(separator, 0.5, EVAS_HINT_FILL);
        elm_box_pack_end(row, separator);
        evas_object_show(separator);
        eina_list_free(children);
     }
   Evas_Object *o = elm_label_add(row);
   elm_label_line_wrap_set(o, ELM_WRAP_NONE);
   elm_object_text_set(o, label);
   evas_object_size_hint_weight_set(o, 0.0, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(o, 0.5, 0.5);
   elm_box_pack_end(row, o);
   evas_object_show(o);
}

Eina_Bool
toolbar_add(Editor      *ed,
            Evas_Object *parent EINA_UNUSED)
{
   Elm_Object_Item *eoi;
   unsigned int i;
   char path[PATH_MAX];
   Evas_Object *actions = toolbar_row_add(ed, "war2edit.toolbar.actions");
   Evas_Object *options = toolbar_row_add(ed, "war2edit.toolbar.options");

#define SEG_IT_ADD(seg_, file_, label_, tip_, value_) \
   do { \
      snprintf(path, sizeof(path), "%s/images/%s", elm_app_data_dir_get(), file_); \
      _segment_item_add(seg_, path, label_, tip_, value_); \
   } while (0)
#define GROUP(index_, row_) \
   do { \
      ed->segs[index_] = toolbar_group_add(ed, row_, EINA_TRUE); \
   } while (0)
   toolbar_heading_add(actions, "<b>Terrain:</b>");
   GROUP(SEG_ACTION, actions);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "selection.png", "Select", "Select and move map units", AS);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "water.png", "Water", "Paint water and coastlines", AW);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "ground.png", "Dirt", "Paint bare ground", AN);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "grass.png", "Grass", "Paint grass terrain", AC);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "trees.png", "Trees", "Place trees and forests", AT);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "rocks.png", "Rocks", "Place rock terrain", AR);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "human_walls.png", "Human wall", "Build human walls", AH);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "orc_walls.png", "Orc wall", "Build orc walls", AO);

   toolbar_heading_add(options, "<b>Size:</b>");
   GROUP(SEG_RADIUS, options);
   SEG_IT_ADD(ed->segs[SEG_RADIUS], "brush_small.png", "Small", "Use a small brush", RS);
   SEG_IT_ADD(ed->segs[SEG_RADIUS], "brush_medium.png", "Medium", "Use a medium brush", RM);
   SEG_IT_ADD(ed->segs[SEG_RADIUS], "brush_big.png", "Large", "Use a large brush", RB);

   toolbar_heading_add(options, "<b>Mode:</b>");
   GROUP(SEG_SPREAD, options);
   SEG_IT_ADD(ed->segs[SEG_SPREAD], "sel_squared.png", "Square", "Paint with a square brush", SN);
   SEG_IT_ADD(ed->segs[SEG_SPREAD], "sel_circular.png", "Circle", "Paint with a circular brush", SC);
   SEG_IT_ADD(ed->segs[SEG_SPREAD], "sel_sparkle.png", "Details", "Paint decorative variants on grass or dirt with a square brush", SS);

   toolbar_heading_add(options, "<b>Tint:</b>");
   GROUP(SEG_TINT, options);
   SEG_IT_ADD(ed->segs[SEG_TINT], "light.png", "Light", "Paint the light variation of the selected terrain", TL);
   SEG_IT_ADD(ed->segs[SEG_TINT], "dark.png", "Dark", "Paint the dark variation of the selected terrain", TD);

#undef SEG_IT_ADD
#undef GROUP
   /* Always select the first item without firing editor actions before map setup. */
   editor_sel_action_set(ed, EDITOR_SEL_ACTION_SELECTION);
   editor_sel_spread_set(ed, EDITOR_SEL_SPREAD_NORMAL);
   editor_sel_radius_set(ed, EDITOR_SEL_RADIUS_SMALL);
   editor_sel_tint_set(ed, EDITOR_SEL_TINT_LIGHT);
   ed->toolbar_initializing = EINA_TRUE;
   for (i = 0; i < EINA_C_ARRAY_LENGTH(ed->segs); i++)
     {
        eoi = toolbar_item_at(ed->segs[i], 0);
        elm_toolbar_item_selected_set(eoi, EINA_TRUE);
     }
   ed->toolbar_initializing = EINA_FALSE;
   return EINA_TRUE;
}

void
toolbar_actions_segment_unselect(Editor *ed)
{
   Elm_Object_Item *eoi;

   eoi = elm_toolbar_selected_item_get(ed->segs[SEG_ACTION]);
   if (eoi) elm_toolbar_item_selected_set(eoi, EINA_FALSE);
}

void
toolbar_actions_selected_set(Editor    *ed,
                             int        index,
                             Eina_Bool  selected)
{
   Elm_Object_Item *eoi;

   eoi = toolbar_item_at(ed->segs[SEG_ACTION], index);
   elm_toolbar_item_selected_set(eoi, !!selected);
}
