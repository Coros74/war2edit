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

#define TB_ICON_SIZE       32
#define TB_ITEM_WIDTH      108
#define TB_OPTIONS_WIDTH    86
#define TB_ICON_HEIGHT      46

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



static void
_enable_all_segments(Editor *ed)
{
   unsigned int i, c, j;
   Elm_Object_Item *eoi;

   for (i = 0; i < EINA_C_ARRAY_LENGTH(ed->segs); i++)
     {
        elm_object_disabled_set(ed->segs[i], EINA_FALSE);
        c = (unsigned int)elm_segment_control_item_count_get(ed->segs[i]);
        for (j = 0; j < c; j++)
          {
             eoi = elm_segment_control_item_get(ed->segs[i], j);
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
   eoi = elm_segment_control_item_get(ed->segs[segment], item);
   elm_object_item_disabled_set(eoi, EINA_TRUE);
}


/*============================================================================*
 *                                  Callbacks                                 *
 *============================================================================*/

static void
_seg_changed_cb(void        *data,
                Evas_Object *obj,
                void        *info EINA_UNUSED)
{
   Editor *const ed = data;
   Editor_Sel sel;
   Elm_Object_Item *eoi;

   eoi = elm_segment_control_item_selected_get(obj);
   if (!eoi) return;
   sel = *((uint16_t *)elm_object_item_data_get(eoi));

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
         editor_sel_radius_set(ed, EDITOR_SEL_RADIUS_SMALL);
         elm_object_disabled_set(ed->segs[SEG_RADIUS], EINA_TRUE);
         elm_object_disabled_set(ed->segs[SEG_SPREAD], EINA_TRUE);
         /* Fall through */

      case EDITOR_SEL_ACTION_TREES:
      case EDITOR_SEL_ACTION_ROCKS:
         editor_sel_tint_set(ed, EDITOR_SEL_TINT_LIGHT);
         elm_object_disabled_set(ed->segs[SEG_TINT], EINA_TRUE);
         /* Fall through */

      case EDITOR_SEL_ACTION_WATER:
         if (editor_sel_spread_get(ed) == EDITOR_SEL_SPREAD_SPECIAL)
           editor_sel_spread_set(ed, EDITOR_SEL_SPREAD_NORMAL);
         _subitem_disable(ed, SEG_SPREAD, 2);
         break;

      default:
        bitmap_cursor_visibility_set(ed, EINA_TRUE);
        bitmap_cursor_size_set(ed, 1, 1);
        break;
     }

   /* Safely unset the unit selection */
   menu_unit_selection_reset(ed);
}

/*============================================================================*
 *                                 Private API                                *
 *============================================================================*/

static Evas_Object *
_segment_add(const Editor  *ed,
             Evas_Object   *parent,
             Evas_Smart_Cb  cb)
{
   Evas_Object *o;

   o = elm_segment_control_add(parent);
   evas_object_size_hint_weight_set(o, 0.0, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(o, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_smart_callback_add(o, "changed", cb, ed);
   evas_object_show(o);

   return o;
}

static Elm_Object_Item *
_segment_item_add(Evas_Object  *seg,
                  const char   *img,
                  const char   *label,
                  const char   *tooltip,
                  unsigned int  val)
{
   Elm_Object_Item *eoi;
   Evas_Object *ic;

   ic = elm_icon_add(seg);
   elm_image_file_set(ic, img, NULL);
   evas_object_size_hint_weight_set(ic, 0.0, 0.0);
   evas_object_size_hint_align_set(ic, 0.5, 0.5);
   evas_object_size_hint_min_set(ic, TB_ICON_SIZE, TB_ICON_SIZE);
   elm_image_resizable_set(ic, EINA_TRUE, EINA_TRUE);
   evas_object_size_hint_aspect_set(ic, EVAS_ASPECT_CONTROL_BOTH, 1, 1);
   evas_object_show(ic);

   eoi = elm_segment_control_item_add(seg, ic, label);
   elm_object_item_tooltip_text_set(eoi, tooltip);
   elm_object_item_data_set(eoi, (void *)(&(_selections[val])));

   return eoi;
}

static void
_segment_size_autoset(Evas_Object  *seg,
                      unsigned int  count,
                      unsigned int  width)
{
   evas_object_size_hint_min_set(seg, count * width, TB_ICON_HEIGHT);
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
   elm_scroller_policy_set(scroll, ELM_SCROLLER_POLICY_AUTO,
                          ELM_SCROLLER_POLICY_OFF);
   elm_scroller_bounce_set(scroll, EINA_FALSE, EINA_FALSE);
   elm_scroller_content_min_limit(scroll, EINA_FALSE, EINA_TRUE);
   evas_object_size_hint_weight_set(scroll, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(scroll, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_horizontal_set(row, EINA_TRUE);
   elm_box_padding_set(row, 4, 0);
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
   Evas_Object *o = elm_label_add(row);
   elm_object_text_set(o, label);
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
      ed->segs[index_] = _segment_add(ed, row_, _seg_changed_cb); \
      elm_box_pack_end(row_, ed->segs[index_]); \
   } while (0)
#define SIZE(index_, count_, width_) \
   _segment_size_autoset(ed->segs[index_], count_, width_)

   toolbar_heading_add(actions, "<b>Terrain</b>");
   GROUP(SEG_ACTION, actions);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "selection.png", "Select", "Select and move map units", AS);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "water.png", "Water", "Paint water and coastlines", AW);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "ground.png", "Dirt", "Paint bare ground", AN);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "grass.png", "Grass", "Paint grass terrain", AC);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "trees.png", "Trees", "Place trees and forests", AT);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "rocks.png", "Rocks", "Place rock terrain", AR);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "human_walls.png", "Human wall", "Build human walls", AH);
   SEG_IT_ADD(ed->segs[SEG_ACTION], "orc_walls.png", "Orc wall", "Build orc walls", AO);
   SIZE(SEG_ACTION, 8, TB_ITEM_WIDTH + 8);

   toolbar_heading_add(options, "<b>Size</b>");
   GROUP(SEG_RADIUS, options);
   SEG_IT_ADD(ed->segs[SEG_RADIUS], "brush_small.png", "Small", "Use a small brush", RS);
   SEG_IT_ADD(ed->segs[SEG_RADIUS], "brush_medium.png", "Medium", "Use a medium brush", RM);
   SEG_IT_ADD(ed->segs[SEG_RADIUS], "brush_big.png", "Large", "Use a large brush", RB);
   SIZE(SEG_RADIUS, 3, TB_OPTIONS_WIDTH + 10);

   toolbar_heading_add(options, "<b>Shape</b>");
   GROUP(SEG_SPREAD, options);
   SEG_IT_ADD(ed->segs[SEG_SPREAD], "sel_squared.png", "Square", "Paint with a square brush", SN);
   SEG_IT_ADD(ed->segs[SEG_SPREAD], "sel_circular.png", "Circle", "Paint with a circular brush", SC);
   SEG_IT_ADD(ed->segs[SEG_SPREAD], "sel_sparkle.png", "Special", "Use the special terrain spread", SS);
   SIZE(SEG_SPREAD, 3, TB_OPTIONS_WIDTH + 10);

   toolbar_heading_add(options, "<b>Tint</b>");
   GROUP(SEG_TINT, options);
   SEG_IT_ADD(ed->segs[SEG_TINT], "light.png", "Light", "Paint the light variation of the selected terrain", TL);
   SEG_IT_ADD(ed->segs[SEG_TINT], "dark.png", "Dark", "Paint the dark variation of the selected terrain", TD);
   SIZE(SEG_TINT, 2, TB_OPTIONS_WIDTH + 10);

#undef SEG_IT_ADD
#undef GROUP
#undef SIZE
   /* Always select the first item. */
   for (i = 0; i < EINA_C_ARRAY_LENGTH(ed->segs); i++)
     {
        eoi = elm_segment_control_item_get(ed->segs[i], 0);
        elm_segment_control_item_selected_set(eoi, EINA_TRUE);
     }
   return EINA_TRUE;
}

void
toolbar_actions_segment_unselect(Editor *ed)
{
   Elm_Object_Item *eoi;

   eoi = elm_segment_control_item_selected_get(ed->segs[SEG_ACTION]);
   if (eoi) elm_segment_control_item_selected_set(eoi, EINA_FALSE);
}

void
toolbar_actions_selected_set(Editor    *ed,
                             int        index,
                             Eina_Bool  selected)
{
   Elm_Object_Item *eoi;

   eoi = elm_segment_control_item_get(ed->segs[SEG_ACTION], index);
   elm_segment_control_item_selected_set(eoi, !!selected);
}
