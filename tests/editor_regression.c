/* Regression tests for coastal units and file-selector initialization.
 * Compiled only when WAR2EDIT_BUILD_TESTS is enabled. */
#include "war2edit.h"

#define REQUIRE(condition) do { \
   if (!(condition)) { fprintf(stderr, "FAIL: %s (line %d)\n", #condition, __LINE__); return EXIT_FAILURE; } \
} while (0)

static const Pud_Unit coast_units[] = {
   PUD_UNIT_HUMAN_SHIPYARD, PUD_UNIT_ORC_SHIPYARD,
   PUD_UNIT_HUMAN_FOUNDRY, PUD_UNIT_ORC_FOUNDRY,
   PUD_UNIT_HUMAN_REFINERY, PUD_UNIT_ORC_REFINERY
};

static Eina_Bool
has_unit(const Pud *pud, unsigned int x, unsigned int y, Pud_Unit type, Pud_Player player)
{
   unsigned int i;
   for (i = 0; i < pud->units_count; ++i)
     if (pud->units[i].x == x && pud->units[i].y == y &&
         pud->units[i].type == type && pud->units[i].player == player)
       return EINA_TRUE;
   return EINA_FALSE;
}

/* A newly loaded map must have real pixels even before the scroller lays out. */
static Eina_Bool
corner_tiles_rendered(Editor *ed)
{
   cairo_surface_t *surf = ed->bitmap.surf;
   cairo_surface_flush(surf);
   unsigned char *data = cairo_image_surface_get_data(surf);
   int stride = cairo_image_surface_get_stride(surf);
   int width = cairo_image_surface_get_width(surf);
   int height = cairo_image_surface_get_height(surf);
   if (!data || width < 32 || height < 32) return EINA_FALSE;
   for (int row = 0; row < 2; ++row)
     for (int col = 0; col < 2; ++col)
       {
          int y = row ? height - 16 : 16;
          int x = col ? width - 16 : 16;
          uint32_t pixel;
          memcpy(&pixel, data + y * stride + x * 4, sizeof(pixel));
          if (!(pixel >> 24)) return EINA_FALSE;
       }
   return EINA_TRUE;
}

/* Verify the live widget layout and commands, not only their presence. */
static void
toolbar_pump(void)
{
   for (int i = 0; i < 20; ++i)
     {
        ecore_main_loop_iterate_may_block(EINA_FALSE);
        usleep(10000);
     }
}

static int
toolbar_regression(Editor *ed)
{
   static const char *const command_names[] = {
      "new", "open", "save", "saveas", "undo", "redo", "properties",
      "units", "players", "terrain", "minimap", "unitlist", "about"
   };
   static const int counts[] = {2, 3, 3, 8};
   Evas *canvas = evas_object_evas_get(ed->win);
   int map_y, map_h, x, y, w, h;
   toolbar_pump();
   evas_object_geometry_get(ed->scroller, &x, &map_y, &w, &map_h);
   fprintf(stderr, "Toolbar map geometry %d,%d %dx%d\n", x, map_y, w, map_h);
   evas_object_geometry_get(ed->win, &x, &y, &w, &h);
   fprintf(stderr, "Toolbar window geometry %d,%d %dx%d\n", x,y,w,h);
   evas_object_geometry_get(ed->lay, &x, &y, &w, &h);
   fprintf(stderr, "Toolbar layout geometry %d,%d %dx%d\n", x,y,w,h);
   evas_object_geometry_get(ed->mainbox, &x, &y, &w, &h);
   fprintf(stderr, "Toolbar mainbox geometry %d,%d %dx%d\n", x,y,w,h);
   edje_object_part_geometry_get(ed->edje, "war2edit.main.contents", &x,&y,&w,&h);
   fprintf(stderr, "Toolbar map part geometry %d,%d %dx%d\n", x,y,w,h);
   edje_object_part_geometry_get(ed->edje, "war2edit.toolbar.commands", &x,&y,&w,&h);
   fprintf(stderr, "Toolbar commands part geometry %d,%d %dx%d\n", x,y,w,h);
   REQUIRE(map_y >= 126 && map_y <= 134 && map_h > 100);
   for (unsigned int i = 0; i < EINA_C_ARRAY_LENGTH(command_names); ++i)
     {
        char name[80];
        snprintf(name, sizeof(name), "war2edit.command.%s", command_names[i]);
        Evas_Object *button = evas_object_name_find(canvas, name);
        REQUIRE(button);
        Elm_Object_Item *item = evas_object_data_get(button, "command_item");
        REQUIRE(item && elm_object_item_text_get(item) && *elm_object_item_text_get(item));
        evas_object_geometry_get(button, &x, &y, &w, &h);
        fprintf(stderr, "Toolbar button %s geometry %d,%d %dx%d\n", command_names[i], x,y,w,h);
        REQUIRE(w >= 30 && h >= 26 && y >= 0 && y + h <= map_y);
        if (i == EINA_C_ARRAY_LENGTH(command_names)-1)
          REQUIRE(x+w < 1120);
     }
   for (int group = 0; group < 4; ++group)
     {
        Evas_Object *seg = ed->segs[group];
        REQUIRE(elm_toolbar_items_count(seg) == counts[group]);
        evas_object_geometry_get(seg, &x, &y, &w, &h);
        fprintf(stderr, "Toolbar group %d geometry %d,%d %dx%d\n", group,x,y,w,h);
        REQUIRE(w >= counts[group] * 32 && w <= counts[group] * 100 &&
                h >= 26 && y >= 0 && y + h <= map_y + 1);
        for (int i = 0; i < counts[group]; ++i)
          {
             Elm_Object_Item *item = toolbar_item_at(seg, i);
             const char *label = elm_object_item_text_get(item);
             Evas_Object *view = elm_toolbar_item_object_get(item);
             int item_y, item_h;
             evas_object_geometry_get(view, NULL, &item_y, NULL, &item_h);
             REQUIRE(item_y >= 0 && item_y + item_h <= map_y);
             Evas_Object *icon = elm_toolbar_item_icon_object_get(item);
             REQUIRE(label && *label && icon);
             int icon_w, icon_h;
             evas_object_geometry_get(icon, NULL, NULL, &icon_w, &icon_h);
             fprintf(stderr, "Toolbar %s icon %dx%d\n", label, icon_w, icon_h);
             REQUIRE(icon_w > 0 && icon_h > 0);
          }
     }
   Evas_Object *command_scroll = elm_layout_content_get(ed->lay, "war2edit.toolbar.commands");
   Evas_Object *command_row = elm_object_content_get(command_scroll);
   Eina_List *children = elm_box_children_get(command_row), *l;
   Evas_Object *child;
   int previous_right = -1, caption_center = -1;
   EINA_LIST_FOREACH(children, l, child)
     {
        evas_object_geometry_get(child, &x, &y, &w, &h);
        fprintf(stderr, "Command row child %s %d,%d %dx%d\n", evas_object_type_get(child), x,y,w,h);
        REQUIRE(w > 0 && h > 0 && x >= previous_right && y >= 0 && y+h <= 43);
        previous_right = x+w;
        if (!strcmp(evas_object_type_get(child), "elm_label"))
          caption_center = y + h/2;
        else if (!strcmp(evas_object_type_get(child), "elm_toolbar"))
          {
             Evas_Object *view = elm_toolbar_item_object_get(elm_toolbar_first_item_get(child));
             int by, bh;
             evas_object_geometry_get(view, NULL, &by, NULL, &bh);
             REQUIRE(caption_center >= 0 && abs(caption_center - (by + bh/2)) <= 3);
          }
     }
   eina_list_free(children);
   fprintf(stderr, "Toolbar geometry and icons verified; testing commands\n");
   /* Open the real file-picker through the new command button. */
   Evas_Object *open = evas_object_name_find(canvas, "war2edit.command.open");
   elm_toolbar_item_selected_set(evas_object_data_get(open, "command_item"), EINA_TRUE);
   fprintf(stderr, "Open command returned\n");
   REQUIRE(ed->fs != NULL);
   REQUIRE(!elm_toolbar_item_selected_get(evas_object_data_get(open, "command_item")));
   editor_file_selector_close(ed);

   Evas_Object *players = evas_object_name_find(canvas, "war2edit.command.players");
   Elm_Object_Item *players_item = evas_object_data_get(players, "command_item");
   for (int i = 0; i < 2; ++i)
     {
        elm_toolbar_item_selected_set(players_item, EINA_TRUE);
        toolbar_pump();
        REQUIRE(!elm_toolbar_item_selected_get(players_item));
        REQUIRE(evas_object_visible_get(ed->playersmenu));
        elm_menu_close(ed->playersmenu);
     }

   fprintf(stderr, "Testing terrain selection\n");
   /* Terrain actions retain their original selection and disabled states. */
   toolbar_actions_selected_set(ed, 2, EINA_TRUE); /* dirt */
   Elm_Object_Item *square = toolbar_item_at(ed->segs[1], 0);
   Elm_Object_Item *circle = toolbar_item_at(ed->segs[1], 1);
   Elm_Object_Item *details = toolbar_item_at(ed->segs[1], 2);
   Elm_Object_Item *small = toolbar_item_at(ed->segs[2], 0);
   Elm_Object_Item *medium = toolbar_item_at(ed->segs[2], 1);
   Elm_Object_Item *large = toolbar_item_at(ed->segs[2], 2);
   elm_toolbar_item_selected_set(large, EINA_TRUE);
   REQUIRE(editor_sel_radius_get(ed) == EDITOR_SEL_RADIUS_BIG);
   elm_toolbar_item_selected_set(details, EINA_TRUE);
   REQUIRE(editor_sel_spread_get(ed) == EDITOR_SEL_SPREAD_SPECIAL);
   REQUIRE(elm_toolbar_item_selected_get(details) && !elm_toolbar_item_selected_get(square));
   elm_toolbar_item_selected_set(circle, EINA_TRUE);
   REQUIRE(editor_sel_spread_get(ed) == EDITOR_SEL_SPREAD_CIRCLE);
   REQUIRE(elm_toolbar_item_selected_get(circle) && !elm_toolbar_item_selected_get(details));
   REQUIRE(editor_sel_radius_get(ed) == EDITOR_SEL_RADIUS_BIG);
   REQUIRE(elm_toolbar_item_selected_get(large) && !elm_toolbar_item_selected_get(small));
   elm_toolbar_item_selected_set(medium, EINA_TRUE);
   elm_toolbar_item_selected_set(square, EINA_TRUE);
   REQUIRE(editor_sel_radius_get(ed) == EDITOR_SEL_RADIUS_MEDIUM);
   REQUIRE(elm_toolbar_item_selected_get(medium) && !elm_toolbar_item_selected_get(small));
   /* The native theme renders focus and selection with the same underline.
    * Simulate losing focus on Medium and focusing Small without choosing it. */
   elm_object_item_signal_emit(medium, "elm,highlight,off", "elm");
   evas_object_smart_callback_call(ed->segs[2], "item,unfocused", medium);
   elm_object_item_signal_emit(small, "elm,highlight,on", "elm");
   evas_object_smart_callback_call(ed->segs[2], "item,focused", small);
   toolbar_pump();
   Evas_Object *medium_edje = elm_layout_edje_get(elm_toolbar_item_object_get(medium));
   Evas_Object *small_edje = elm_layout_edje_get(elm_toolbar_item_object_get(small));
   REQUIRE(medium_edje && small_edje);
   REQUIRE(!strcmp(edje_object_part_state_get(medium_edje, "bar", NULL), "selected"));
   REQUIRE(!strcmp(edje_object_part_state_get(small_edje, "bar", NULL), "default"));
   REQUIRE(editor_sel_radius_get(ed) == EDITOR_SEL_RADIUS_MEDIUM);
   elm_toolbar_item_selected_set(details, EINA_TRUE);
   uint16_t ordinary = tile_calculate(TILE_GRASS_LIGHT, TILE_GRASS_LIGHT,
                                     TILE_GRASS_LIGHT, TILE_GRASS_LIGHT,
                                     TILE_RANDOMIZE, PUD_ERA_FOREST);
   uint16_t decorative = tile_calculate(TILE_GRASS_LIGHT, TILE_GRASS_LIGHT,
                                       TILE_GRASS_LIGHT, TILE_GRASS_LIGHT,
                                       TILE_RANDOMIZE | TILE_SPECIAL, PUD_ERA_FOREST);
   REQUIRE((ordinary & 0xf) <= 2 && (decorative & 0xf) > 2);
   toolbar_actions_selected_set(ed, 1, EINA_TRUE);
   REQUIRE(editor_sel_action_get(ed) == EDITOR_SEL_ACTION_WATER);
   REQUIRE(elm_object_item_disabled_get(details));
   REQUIRE(editor_sel_spread_get(ed) == EDITOR_SEL_SPREAD_NORMAL);
   REQUIRE(elm_toolbar_item_selected_get(square) && !elm_toolbar_item_selected_get(details));
   toolbar_actions_selected_set(ed, 6, EINA_TRUE);
   REQUIRE(editor_sel_action_get(ed) == EDITOR_SEL_ACTION_HUMAN_WALLS);
   REQUIRE(elm_object_disabled_get(ed->segs[2]));
   toolbar_actions_selected_set(ed, 0, EINA_TRUE);
   REQUIRE(editor_sel_action_get(ed) == EDITOR_SEL_ACTION_SELECTION);

   fprintf(stderr, "Testing view toggles\n");
   /* The toolbar must reserve map space and collapse without shifting cursor
    * coordinates relative to the visible map. */
   Evas_Object *terrain = evas_object_name_find(canvas, "war2edit.command.terrain");
   elm_toolbar_item_selected_set(evas_object_data_get(terrain, "command_item"), EINA_TRUE);
   toolbar_pump();
   evas_object_geometry_get(ed->scroller, NULL, &y, NULL, &h);
   fprintf(stderr, "Toolbar collapsed %d, map y=%d h=%d (was y=%d h=%d) state=%s\n",
           ed->toolbar_hidden, y,h,map_y,map_h,edje_object_part_state_get(ed->edje, "war2edit.main.contents", NULL));
   REQUIRE(ed->toolbar_hidden && y <= map_y - 76 && h > map_h);
   elm_toolbar_item_selected_set(evas_object_data_get(terrain, "command_item"), EINA_TRUE);
   toolbar_pump();
   evas_object_geometry_get(ed->scroller, &x, &y, NULL, NULL);
   fprintf(stderr, "Toolbar expanded %d, map y=%d (was %d)\n", !ed->toolbar_hidden,y,map_y);
   REQUIRE(!ed->toolbar_hidden && y == map_y);
   bitmap_cursor_move(ed, 2, 3);
   edje_object_message_signal_process(ed->edje);
   edje_object_part_geometry_get(ed->edje, "cursor", &w, &h, NULL, NULL);
   int layout_x, layout_y, scroll_x, scroll_y;
   evas_object_geometry_get(ed->lay, &layout_x, &layout_y, NULL, NULL);
   elm_scroller_region_get(ed->scroller, &scroll_x, &scroll_y, NULL, NULL);
   fprintf(stderr, "Cursor geometry %d,%d expected %d,%d\n", w + layout_x,h + layout_y,x + 64 - scroll_x,y + 96 - scroll_y);
   REQUIRE(w + layout_x == x + 64 - scroll_x && h + layout_y == y + 96 - scroll_y);

   Evas_Object *minimap = evas_object_name_find(canvas, "war2edit.command.minimap");
   Elm_Object_Item *minimap_item = evas_object_data_get(minimap, "command_item");
   elm_toolbar_item_selected_set(minimap_item, EINA_TRUE);
   toolbar_pump();
   REQUIRE(ed->minimap.menu && evas_object_visible_get(ed->minimap.menu));
   REQUIRE(!strcmp(elm_object_item_text_get(elm_menu_first_item_get(ed->minimap.menu)),
                   "Hide minimap"));
   minimap_test_toggle(ed);
   toolbar_pump();
   REQUIRE(ed->minimap_hidden && !evas_object_visible_get(ed->minimap.rect));
   elm_toolbar_item_selected_set(minimap_item, EINA_TRUE);
   toolbar_pump();
   REQUIRE(!strcmp(elm_object_item_text_get(elm_menu_first_item_get(ed->minimap.menu)),
                   "Show minimap"));
   minimap_test_toggle(ed);
   toolbar_pump();
   REQUIRE(!ed->minimap_hidden && evas_object_visible_get(ed->minimap.rect));

   int baseline_x = -1, baseline_y = -1;
   evas_object_geometry_get(ed->scroller, &x, &y, &w, &h);
   for (Minimap_Corner corner = MINIMAP_BOTTOM_LEFT; corner < MINIMAP_CORNER_COUNT; ++corner)
     {
        int mx, my, mw, mh, vx, vy, vw, vh, sx, sy, sw, sh;
        Eina_Bool right = corner == MINIMAP_BOTTOM_RIGHT || corner == MINIMAP_TOP_RIGHT;
        Eina_Bool top = corner == MINIMAP_TOP_LEFT || corner == MINIMAP_TOP_RIGHT;
        elm_scroller_region_get(ed->scroller, NULL, NULL, &sw, &sh);
        elm_scroller_region_show(ed->scroller, 0, 0, sw, sh);
        minimap_test_choose(ed, corner);
        toolbar_pump();
        evas_object_geometry_get(ed->minimap.map, &mx, &my, &mw, &mh);
        evas_object_geometry_get(ed->minimap.rect, &vx, &vy, &vw, &vh);
        fprintf(stderr, "Minimap corner %d viewport %d,%d %dx%d, image %d,%d %dx%d\n",
                corner, vx, vy, vw, vh, mx, my, mw, mh);
        REQUIRE(mw > 0 && mh > 0 && mx >= x && mx + mw <= x + w);
        REQUIRE(my >= y && my + mh <= y + h);
        REQUIRE(right ? mx > x + w/2 : mx < x + 16);
        REQUIRE(top ? my < y + 16 : my + mh > y + h - 40);
        REQUIRE(vx >= mx && vy >= my && vx + vw <= mx + mw && vy + vh <= my + mh);

        /* The same image-relative click must pan identically in all corners. */
        minimap_test_click(ed, mx + (3 * mw) / 4, my + (3 * mh) / 4);
        toolbar_pump();
        elm_scroller_region_get(ed->scroller, &sx, &sy, NULL, NULL);
        int cx, cy;
        edje_object_message_signal_process(ed->edje);
        edje_object_part_geometry_get(ed->edje, "cursor", &cx, &cy, NULL, NULL);
        REQUIRE(cx + layout_x == x + 64 - sx && cy + layout_y == y + 96 - sy);
        if (corner == MINIMAP_BOTTOM_LEFT)
          {
             baseline_x = sx;
             baseline_y = sy;
             REQUIRE(baseline_y > 0);
          }
        else
          REQUIRE(sx == baseline_x && sy == baseline_y);
     }
   minimap_test_toggle(ed);
   minimap_test_toggle(ed);
   REQUIRE(!ed->minimap_hidden && ed->minimap.corner == MINIMAP_TOP_RIGHT);
   fprintf(stderr, "PASS: all four minimap corners, click navigation, and visibility\n");
   Evas_Object *list = evas_object_name_find(canvas, "war2edit.command.unitlist");
   elm_toolbar_item_selected_set(evas_object_data_get(list, "command_item"), EINA_TRUE);
   toolbar_pump();
   REQUIRE(ed->unit_list_visible);
   elm_toolbar_item_selected_set(evas_object_data_get(list, "command_item"), EINA_TRUE);
   toolbar_pump();
   REQUIRE(!ed->unit_list_visible);
   fprintf(stderr, "PASS: labeled toolbar geometry, commands, brush states, view toggles, and cursor alignment\n");
   return EXIT_SUCCESS;
}

static int
new_map_dialog_regression(Editor *ed)
{
   fprintf(stderr, "Testing new map modal\n");
   REQUIRE(ed && ed->mainconfig && ed->inwin);
   Evas *canvas = evas_object_evas_get(ed->inwin);
   Evas_Object *create = evas_object_name_find(canvas, "war2edit.newmap.create");
   int w, h, x, y, bw, bh;
   toolbar_pump();
   evas_object_geometry_get(ed->inwin, NULL, NULL, &w, &h);
   REQUIRE(create != NULL);
   evas_object_geometry_get(create, &x, &y, &bw, &bh);
   fprintf(stderr, "New Map modal %dx%d, Create button %d,%d %dx%d\n",
           w,h,x,y,bw,bh);
   REQUIRE(evas_object_visible_get(ed->inwin) && w >= 400 && h >= 300);
#ifdef _WIN32
   REQUIRE(elm_object_disabled_get(ed->lay));
#else
   REQUIRE(elm_win_modal_get(ed->inwin));
#endif
   REQUIRE(evas_object_visible_get(create) && x >= 0 && y >= 0 &&
           bw >= 24 && bh >= 24 && x+bw <= w && y+bh <= h);
   /* Confirm the Create button is the top hit target. Xvfb can reject
    * synthetic mouse events when a transient does not receive WM focus. */
   Evas_Object *hit = evas_object_top_at_xy_get(canvas, x+bw/2, y+bh/2,
                                               EINA_FALSE, EINA_FALSE);
   Eina_Bool found = EINA_FALSE;
   for (Evas_Object *o = hit; o; o = evas_object_smart_parent_get(o))
     {
        fprintf(stderr, "New Map hit object %s\n", evas_object_type_get(o));
        if (o == create) { found = EINA_TRUE; break; }
     }
   /* Evas may return the top-level smart container rather than its child. */
   for (Evas_Object *o = create; o && !found; o = evas_object_smart_parent_get(o))
     if (o == hit) found = EINA_TRUE;
   REQUIRE(found || hit == evas_object_data_get(ed->inwin, "dialog_root"));
   /* Invoke the actual control callback once the hit/stacking check passes. */
   evas_object_smart_callback_call(create, "clicked", NULL);
   toolbar_pump();
   REQUIRE(!ed->mainconfig && !ed->inwin);
#ifdef _WIN32
   REQUIRE(!elm_object_disabled_get(ed->lay));
#endif
   return EXIT_SUCCESS;
}

/* Start locations are independent markers, not units anchored below the cell. */
static int
start_location_regression(const char *input)
{
   Editor *ed = editor_new(input, 0);
   REQUIRE(ed);
   toolbar_pump();
   unsigned int count = ed->pud->units_count;
   int rx, ry, sx, sy, cw, ch;
   evas_object_geometry_get(ed->scroller, &rx, &ry, NULL, NULL);
   elm_scroller_region_get(ed->scroller, &sx, &sy, NULL, NULL);
   bitmap_cell_size_get(ed, &cw, &ch);
   REQUIRE(ed->start_locations[PUD_PLAYER_RED].x == 1);
   REQUIRE(ed->start_locations[PUD_PLAYER_RED].y == 1);

   /* Select and delete a marker and a normal unit by their map positions. */
   sel_start(ed, rx - sx + cw + 1, ry - sy + ch + 1, EINA_FALSE);
   sel_update(ed, cw, 0);
   sel_end(ed);
   REQUIRE(ed->sel.selections == 2);
   editor_handle_delete(ed);
   REQUIRE(ed->cells[1][1].start_location == CELL_NOT_START_LOCATION);
   REQUIRE(ed->cells[1][2].unit_below == PUD_UNIT_NONE);
   REQUIRE(ed->start_locations[PUD_PLAYER_RED].x == -1);
   REQUIRE(ed->pud->units_count == count - 2 && sel_empty_is(ed));

   /* Direct terrain edits remove markers and reject later placement there. */
   const uint8_t terrain[] = { TILE_WATER_LIGHT, TILE_TREES };
   ed->sel_player = PUD_PLAYER_RED;
   ed->sel_unit = PUD_UNIT_HUMAN_START;
   bitmap_cursor_size_set(ed, 1, 1);
   for (unsigned int k = 0; k < EINA_C_ARRAY_LENGTH(terrain); ++k)
     {
        unsigned int x = 3 + k, y = 2;
        REQUIRE(bitmap_tile_set(ed, x, y, TILE_GRASS_LIGHT, TILE_GRASS_LIGHT,
                                TILE_GRASS_LIGHT, TILE_GRASS_LIGHT, 0, EINA_TRUE));
        bitmap_cursor_state_evaluate(ed, x, y);
        REQUIRE(bitmap_cursor_enabled_get(ed));
        REQUIRE(bitmap_unit_set(ed, ed->sel_unit, ed->sel_player, 0, x, y, 1, 1, 0)
                == UNIT_START_LOCATION);
        REQUIRE(editor_unit_ref(ed, x, y, UNIT_START_LOCATION));
        REQUIRE(ed->start_locations[PUD_PLAYER_RED].x == (int)x);
        REQUIRE(bitmap_tile_set(ed, x, y, terrain[k], terrain[k],
                                terrain[k], terrain[k], 0, EINA_TRUE));
        REQUIRE(ed->cells[y][x].start_location == CELL_NOT_START_LOCATION);
        REQUIRE(ed->start_locations[PUD_PLAYER_RED].x == -1);
        bitmap_cursor_state_evaluate(ed, x, y);
        REQUIRE(!bitmap_cursor_enabled_get(ed));
        REQUIRE(ed->pud->units_count == count - 2);
     }
   REQUIRE(editor_sync(ed));
   REQUIRE(!has_unit(ed->pud, 1, 1, PUD_UNIT_HUMAN_START, PUD_PLAYER_RED));
   REQUIRE(has_unit(ed->pud, 1, 4, PUD_UNIT_ORC_START, PUD_PLAYER_BLUE));
   editor_free(ed);
   fprintf(stderr, "PASS: start marker selection, deletion, invalid terrain, and unit bookkeeping\n");
   return EXIT_SUCCESS;
}

/* Exercise the actual resource controls and ensure the compact dialog
 * starts at its content size rather than the old 640x520 preset. */
static int
unit_properties_regression(const char *input, const char *dir)
{
   Editor *ed = editor_new(input, 0);
   REQUIRE(ed && ed->saved);
   const unsigned int x = 8, y = 20;
   const unsigned int width = pud_unit_size_get(PUD_UNIT_GOLD_MINE);
   REQUIRE(width > 1);
   REQUIRE(bitmap_unit_set(ed, PUD_UNIT_GOLD_MINE, PUD_PLAYER_NEUTRAL, 0,
                           x, y, width, width, 24) == UNIT_BELOW);
   REQUIRE(editor_unit_ref(ed, x, y, UNIT_BELOW));
   unsigned int count = ed->pud->units_count;

   unitselector_show(ed, x + 1, y + 1);
   REQUIRE(ed->inwin && !strcmp(elm_win_title_get(ed->inwin), "Unit Properties"));
   Evas *canvas = evas_object_evas_get(ed->inwin);
   Evas_Object *slider = evas_object_name_find(canvas, "war2edit.unitprops.slider");
   Evas_Object *amount = evas_object_name_find(canvas, "war2edit.unitprops.amount");
   Evas_Object *minus = evas_object_name_find(canvas, "war2edit.unitprops.minus");
   Evas_Object *plus = evas_object_name_find(canvas, "war2edit.unitprops.plus");
   Evas_Object *ok = evas_object_name_find(canvas, "war2edit.unitprops.ok");
   Evas_Object *cancel = evas_object_name_find(canvas, "war2edit.unitprops.cancel");
   REQUIRE(slider && amount && minus && plus && ok && cancel);
   REQUIRE(elm_slider_value_get(slider) == 24.0);
   REQUIRE(!strcmp(elm_object_text_get(amount), "Amount: 60,000"));
   double lo, hi;
   elm_slider_min_max_get(slider, &lo, &hi);
   REQUIRE(lo == 1.0 && hi == 255.0);
   toolbar_pump();
   int dw, dh;
   evas_object_geometry_get(ed->inwin, NULL, NULL, &dw, &dh);
   fprintf(stderr, "Compact resource dialog: %dx%d\n", dw, dh);
   REQUIRE(dw >= 220 && dw < 640 && dh >= 100 && dh < 340);
   Evas_Object *controls[] = {slider, amount, minus, plus, ok, cancel};
   for (unsigned int k = 0; k < EINA_C_ARRAY_LENGTH(controls); ++k)
     {
        int xx, yy, ww, hh;
        evas_object_geometry_get(controls[k], &xx, &yy, &ww, &hh);
        fprintf(stderr, "Resource control %s: %d,%d %dx%d\n",
                evas_object_name_get(controls[k]), xx, yy, ww, hh);
        REQUIRE(evas_object_visible_get(controls[k]) && ww > 0 && hh > 0 &&
                xx >= 0 && yy >= 0 && xx + ww <= dw && yy + hh <= dh);
     }

   /* Arrows change one step, the thumb snaps a fractional drag, and
    * cancellation leaves the map's resource value unchanged. */
   evas_object_smart_callback_call(plus, "clicked", NULL);
   REQUIRE(elm_slider_value_get(slider) == 25.0);
   REQUIRE(!strcmp(elm_object_text_get(amount), "Amount: 62,500"));
   evas_object_smart_callback_call(minus, "clicked", NULL);
   REQUIRE(elm_slider_value_get(slider) == 24.0);
   elm_slider_value_set(slider, 30.7);
   evas_object_smart_callback_call(slider, "changed", NULL);
   REQUIRE(elm_slider_value_get(slider) == 31.0);
   REQUIRE(!strcmp(elm_object_text_get(amount), "Amount: 77,500"));
   REQUIRE(ed->cells[y][x].alter_below == 24 && ed->saved);
   evas_object_smart_callback_call(cancel, "clicked", NULL);
   REQUIRE(!ed->inwin && ed->cells[y][x].alter_below == 24 && ed->saved);

   unitselector_show(ed, x, y);
   REQUIRE(ed->inwin);
   canvas = evas_object_evas_get(ed->inwin);
   slider = evas_object_name_find(canvas, "war2edit.unitprops.slider");
   amount = evas_object_name_find(canvas, "war2edit.unitprops.amount");
   minus = evas_object_name_find(canvas, "war2edit.unitprops.minus");
   plus = evas_object_name_find(canvas, "war2edit.unitprops.plus");
   REQUIRE(slider && amount && minus && plus);
   elm_slider_value_set(slider, 1.0);
   evas_object_smart_callback_call(slider, "changed", NULL);
   REQUIRE(elm_object_disabled_get(minus) && !elm_object_disabled_get(plus));
   REQUIRE(!strcmp(elm_object_text_get(amount), "Amount: 2,500"));
   elm_slider_value_set(slider, 255.0);
   evas_object_smart_callback_call(slider, "changed", NULL);
   REQUIRE(!elm_object_disabled_get(minus) && elm_object_disabled_get(plus));
   REQUIRE(!strcmp(elm_object_text_get(amount), "Amount: 637,500"));
   evas_object_smart_callback_call(minus, "clicked", NULL);
   REQUIRE(elm_slider_value_get(slider) == 254.0);
   evas_object_smart_callback_call(plus, "clicked", NULL);
   REQUIRE(elm_slider_value_get(slider) == 255.0);
   /* Feed Return to the focused slider, invoking the real keyboard path. */
   elm_object_focus_set(slider, EINA_TRUE);
   evas_object_focus_set(slider, EINA_TRUE);
   evas_event_feed_key_down(canvas, "Return", "Return", "\r", "\r", 0, NULL);
   if (ed->inwin) evas_event_feed_key_up(canvas, "Return", "Return", "\r", "\r", 0, NULL);
   toolbar_pump();
   REQUIRE(!ed->inwin && !ed->saved && ed->cells[y][x].alter_below == 255);
   REQUIRE(ed->cells[y + 1][x + 1].alter_below == 255);

   unitselector_show(ed, x, y);
   REQUIRE(ed->inwin);
   canvas = evas_object_evas_get(ed->inwin);
   slider = evas_object_name_find(canvas, "war2edit.unitprops.slider");
   amount = evas_object_name_find(canvas, "war2edit.unitprops.amount");
   ok = evas_object_name_find(canvas, "war2edit.unitprops.ok");
   REQUIRE(slider && ok && !strcmp(elm_object_text_get(amount), "Amount: 637,500"));
   evas_object_smart_callback_call(ok, "clicked", NULL);
   REQUIRE(!ed->inwin && ed->cells[y][x].alter_below == 255);

   /* The same slider must be offered for the oil patch. */
   const unsigned int ox = 15, oy = 20;
   const unsigned int ow = pud_unit_size_get(PUD_UNIT_OIL_PATCH);
   REQUIRE(bitmap_unit_set(ed, PUD_UNIT_OIL_PATCH, PUD_PLAYER_NEUTRAL, 0,
                           ox, oy, ow, ow, 10) == UNIT_BELOW);
   REQUIRE(editor_unit_ref(ed, ox, oy, UNIT_BELOW));
   ++count;
   unitselector_show(ed, ox, oy);
   REQUIRE(ed->inwin);
   canvas = evas_object_evas_get(ed->inwin);
   slider = evas_object_name_find(canvas, "war2edit.unitprops.slider");
   amount = evas_object_name_find(canvas, "war2edit.unitprops.amount");
   ok = evas_object_name_find(canvas, "war2edit.unitprops.ok");
   REQUIRE(slider && amount && ok && !strcmp(elm_object_text_get(amount), "Amount: 25,000"));
   elm_slider_value_set(slider, 1.0);
   evas_object_smart_callback_call(slider, "changed", NULL);
   evas_object_smart_callback_call(ok, "clicked", NULL);
   REQUIRE(!ed->inwin && ed->cells[oy][ox].alter_below == 1);

   char path[PATH_MAX];
   snprintf(path, sizeof(path), "%s/unit-properties.pud", dir);
   REQUIRE(editor_save(ed, path));
   Pud *readback = pud_open(path, PUD_OPEN_MODE_R);
   REQUIRE(readback && readback->units_count == count);
   Eina_Bool gold_ok = EINA_FALSE, oil_ok = EINA_FALSE;
   for (unsigned int k = 0; k < readback->units_count; ++k)
     {
        const Pud_Unit_Info *u = &readback->units[k];
        if (u->x == x && u->y == y && u->type == PUD_UNIT_GOLD_MINE) gold_ok = u->alter == 255;
        if (u->x == ox && u->y == oy && u->type == PUD_UNIT_OIL_PATCH) oil_ok = u->alter == 1;
     }
   pud_close(readback);
   REQUIRE(gold_ok && oil_ok);

   /* A standard unit without resources opens an even smaller dialog. */
   unitselector_show(ed, 2, 1);
   REQUIRE(ed->inwin);
   toolbar_pump();
   int unit_w, unit_h;
   evas_object_geometry_get(ed->inwin, NULL, NULL, &unit_w, &unit_h);
   fprintf(stderr, "Compact ordinary unit dialog: %dx%d\n", unit_w, unit_h);
   REQUIRE(unit_w < 640 && unit_h < 340);
   editor_inwin_dismiss(ed);
   editor_free(ed);
   fprintf(stderr, "PASS: stepped resource sliders, compact dialogs, Cancel/Enter/OK and exact min/max PUD round-trip\n");
   return EXIT_SUCCESS;
}

int
editor_regression_run(const char *dir)
{
   char input[PATH_MAX], output[PATH_MAX];
   unsigned int i, x, y, sw, sh;
   unsigned int expected;
   Pud *pud, *saved;
   Editor *ed, *reopened;
   Evas_Object *fs;
   const unsigned int n = sizeof(coast_units) / sizeof(coast_units[0]);
   const uint16_t coast = tile_calculate(TILE_GROUND_LIGHT, TILE_GROUND_LIGHT,
                                        TILE_WATER_LIGHT, TILE_WATER_LIGHT, 0,
                                        PUD_ERA_FOREST);
   snprintf(input, sizeof(input), "%s/coastal-input.pud", dir);
   snprintf(output, sizeof(output), "%s/coastal-output.pud", dir);
   pud = pud_open(NULL, PUD_OPEN_MODE_RW);
   REQUIRE(pud);
   REQUIRE(pud_unit_add(pud, 1, 1, PUD_PLAYER_RED, PUD_UNIT_HUMAN_START, 0));
   REQUIRE(pud_unit_add(pud, 2, 1, PUD_PLAYER_RED, PUD_UNIT_FOOTMAN, 0));
   REQUIRE(pud_unit_add(pud, 1, 4, PUD_PLAYER_BLUE, PUD_UNIT_ORC_START, 0));
   REQUIRE(pud_unit_add(pud, 2, 4, PUD_PLAYER_BLUE, PUD_UNIT_GRUNT, 0));
   for (i = 0; i < n; ++i)
     {
        const unsigned int ax = 4 + 4 * i;
        sw = sh = pud_unit_size_get(coast_units[i]);
        for (y = 10; y < 10 + sh; ++y)
          for (x = ax; x < ax + sw; ++x)
            REQUIRE(pud_tile_set(pud, x, y, coast));
        REQUIRE(pud_unit_add(pud, ax, 10, (i % 2) ? PUD_PLAYER_BLUE : PUD_PLAYER_RED,
                             coast_units[i], 0));
     }
   expected = pud->units_count;
   REQUIRE(pud_check(pud, NULL) == PUD_ERROR_NONE);
   REQUIRE(pud_write(pud, input));
   pud_close(pud);

   /* Use the actual application load and save entry points. */
   ed = editor_new(input, 0);
   REQUIRE(ed);
   REQUIRE(ed->pud->units_count == expected);
   REQUIRE(corner_tiles_rendered(ed));
   /* Force the layout-independent case, then clear the existing pixels so
    * passing requires repainting the distant tiles, not just retaining them. */
   evas_object_resize(ed->bitmap.img, 0, 0);
   cairo_save(ed->bitmap.cr);
   cairo_set_operator(ed->bitmap.cr, CAIRO_OPERATOR_CLEAR);
   cairo_paint(ed->bitmap.cr);
   cairo_restore(ed->bitmap.cr);
   bitmap_refresh(ed, NULL);
   REQUIRE(corner_tiles_rendered(ed));
   fprintf(stderr, "PASS: loaded map renders all corners before widget layout\n");
   REQUIRE(editor_save(ed, output));
   saved = pud_open(output, PUD_OPEN_MODE_R);
   REQUIRE(saved && saved->units_count == expected);
   for (i = 0; i < n; ++i)
     REQUIRE(has_unit(saved, 4 + 4 * i, 10, coast_units[i],
                      (i % 2) ? PUD_PLAYER_BLUE : PUD_PLAYER_RED));
   pud_close(saved);
   fprintf(stderr, "PASS: six coastal structures saved and parsed\n");

   /* Placement on an occupied coast must not overwrite unit anchors. */
   ed->sel_unit = PUD_UNIT_HUMAN_SHIPYARD;
   bitmap_cursor_size_set(ed, pud_unit_size_get(ed->sel_unit), pud_unit_size_get(ed->sel_unit));
   bitmap_cursor_state_evaluate(ed, 4, 10);
   Eina_Bool collision_ok = !bitmap_cursor_enabled_get(ed);
   if (!collision_ok) fprintf(stderr, "FAIL: coastal placement accepted occupied footprint\n");

   /* Repainting the same shoreline must not delete a valid building. */
   Eina_Bool repaint_ok = bitmap_tile_set(ed, 4, 10, TILE_GROUND_LIGHT, TILE_GROUND_LIGHT,
                                          TILE_WATER_LIGHT, TILE_WATER_LIGHT, 0, EINA_TRUE) &&
                           ed->cells[10][4].unit_below == PUD_UNIT_HUMAN_SHIPYARD &&
                           ed->pud->units_count == expected;
   if (!repaint_ok) fprintf(stderr, "FAIL: compatible shore repaint deleted shipyard\n");
   REQUIRE(collision_ok);
   REQUIRE(repaint_ok);
   bitmap_cursor_state_evaluate(ed, ed->pud->map_w - 1, ed->pud->map_h - 1);
   REQUIRE(!bitmap_cursor_enabled_get(ed));

   /* Check a newly placed shipyard on an otherwise free shoreline. */
   sw = sh = pud_unit_size_get(ed->sel_unit);
   for (y = 18; y < 18 + sh; ++y)
     for (x = 4; x < 4 + sw; ++x)
       REQUIRE(bitmap_tile_set(ed, x, y, TILE_GROUND_LIGHT, TILE_GROUND_LIGHT,
                               TILE_WATER_LIGHT, TILE_WATER_LIGHT, 0, EINA_TRUE));
   bitmap_cursor_state_evaluate(ed, 4, 18);
   REQUIRE(bitmap_cursor_enabled_get(ed));
   REQUIRE(bitmap_unit_set(ed, PUD_UNIT_HUMAN_SHIPYARD, PUD_PLAYER_RED, 0,
                          4, 18, sw, sh, 0) == UNIT_BELOW);
   REQUIRE(editor_unit_ref(ed, 4, 18, UNIT_BELOW));
   REQUIRE(editor_save(ed, output));
   REQUIRE(ed->filename && !strcmp(ed->filename, output));
   reopened = editor_new(output, 0);
   REQUIRE(reopened && reopened->pud->units_count == expected + 1);
   REQUIRE(toolbar_regression(reopened) == EXIT_SUCCESS);
   REQUIRE(corner_tiles_rendered(reopened));
   REQUIRE(reopened->cells[18][4].unit_below == PUD_UNIT_HUMAN_SHIPYARD);
   for (i = 0; i < n; ++i)
     REQUIRE(reopened->cells[10][4 + 4 * i].unit_below == coast_units[i]);
   fprintf(stderr, "PASS: edit, save, and reopen preserves all coastal structures\n");

   /* Create a real nested directory and a valid PUD for the file picker. */
   char nested[PATH_MAX], nested_file[PATH_MAX], saved_file[PATH_MAX];
   snprintf(nested, sizeof(nested), "%s/maps", dir);
   snprintf(nested_file, sizeof(nested_file), "%s/maps/nested.pud", dir);
   snprintf(saved_file, sizeof(saved_file), "%s/maps/saved.pud", dir);
   REQUIRE(ecore_file_mkdir(nested));
   REQUIRE(ecore_file_cp(output, nested_file));
   fs = editor_file_selector_add(reopened, EINA_FALSE);
   REQUIRE(fs && filepicker_test_has_row(fs, "maps"));
   REQUIRE(filepicker_test_has_row(fs, "coastal-output.pud"));
   REQUIRE(filepicker_test_select(fs, "maps"));
   REQUIRE(filepicker_test_has_row(fs, "nested.pud"));
   REQUIRE(filepicker_test_select(fs, "nested.pud"));
   unsigned int count = editors_count();
   filepicker_test_submit(fs, NULL);
   REQUIRE(editors_count() == count + 1);
   fprintf(stderr, "PASS: Open shows actual directory/file rows, navigates and opens PUD\n");

   fs = editor_file_selector_add(reopened, EINA_TRUE);
   REQUIRE(fs && filepicker_test_has_row(fs, "maps"));
   REQUIRE(filepicker_test_select(fs, "maps"));
   filepicker_test_submit(fs, "saved.pud");
   REQUIRE(ecore_file_exists(saved_file));
   saved = pud_open(saved_file, PUD_OPEN_MODE_R);
   REQUIRE(saved && saved->units_count == expected + 1);
   pud_close(saved);
   fprintf(stderr, "PASS: Save As navigates to clicked folder and writes valid PUD\n");

   /* Normalize new names, retain an existing suffix, and confirm overwrite
    * against the actual suffixed destination rather than the typed name. */
   char automatic[PATH_MAX], unsuffixed[PATH_MAX], uppercase[PATH_MAX], other[PATH_MAX];
   snprintf(automatic, sizeof(automatic), "%s/maps/automatic.pud", dir);
   snprintf(unsuffixed, sizeof(unsuffixed), "%s/maps/automatic", dir);
   snprintf(uppercase, sizeof(uppercase), "%s/maps/UPPER.PUD", dir);
   snprintf(other, sizeof(other), "%s/maps/other.map.pud", dir);
   fs = editor_file_selector_add(reopened, EINA_TRUE);
   REQUIRE(fs);
   filepicker_test_submit(fs, "automatic");
   REQUIRE(ecore_file_exists(automatic) && !ecore_file_exists(unsuffixed));
   REQUIRE(reopened->filename && !strcmp(reopened->filename, automatic));
   saved = pud_open(automatic, PUD_OPEN_MODE_R);
   REQUIRE(saved && saved->units_count == expected + 1);
   pud_close(saved);

   fs = editor_file_selector_add(reopened, EINA_TRUE);
   REQUIRE(fs);
   filepicker_test_submit(fs, "automatic");
   REQUIRE(reopened->fs == fs); /* first click must request overwrite */
   filepicker_test_submit(fs, NULL);
   REQUIRE(!reopened->fs);
   fs = editor_file_selector_add(reopened, EINA_TRUE);
   REQUIRE(fs);
   filepicker_test_submit(fs, "UPPER.PUD");
   REQUIRE(ecore_file_exists(uppercase));
   REQUIRE(reopened->filename && !strcmp(reopened->filename, uppercase));
   fs = editor_file_selector_add(reopened, EINA_TRUE);
   REQUIRE(fs);
   filepicker_test_submit(fs, "other.map");
   REQUIRE(ecore_file_exists(other));
   REQUIRE(reopened->filename && !strcmp(reopened->filename, other));
   REQUIRE(ecore_file_cp(automatic, unsuffixed));
   fs = editor_file_selector_add(reopened, EINA_FALSE);
   REQUIRE(fs && filepicker_test_has_row(fs, "automatic"));
   unsigned int old_count = editors_count();
   filepicker_test_submit(fs, "automatic");
   REQUIRE(editors_count() == old_count + 1);
   fprintf(stderr, "PASS: automatic PUD extension, overwrite confirmation, and legacy Open\n");
   fs = editor_file_selector_add(reopened, EINA_FALSE);
   REQUIRE(fs && filepicker_test_has_row(fs, "saved.pud"));
   count = editors_count();
   filepicker_test_submit(fs, output);
   REQUIRE(editors_count() == count + 1);
   fprintf(stderr, "PASS: Open accepts a typed absolute path\n");
   fprintf(stderr, "Testing initial New Map startup\n");
   Editor *fresh = editor_new(NULL, 0);
   REQUIRE(fresh && corner_tiles_rendered(fresh));
   REQUIRE(new_map_dialog_regression(fresh) == EXIT_SUCCESS);
   /* The New command must create another editor with a working modal. */
   unsigned int before_new = editors_count();
   Evas_Object *new_button = evas_object_name_find(evas_object_evas_get(fresh->win),
                                                    "war2edit.command.new");
   REQUIRE(new_button);
   elm_toolbar_item_selected_set(evas_object_data_get(new_button, "command_item"), EINA_TRUE);
   REQUIRE(editors_count() == before_new + 1);
   REQUIRE(new_map_dialog_regression(editor_test_latest_get()) == EXIT_SUCCESS);
   fprintf(stderr, "PASS: startup and toolbar New Map dialogs are visible and clickable\n");
   fprintf(stderr, "PASS: new map renders without mouse input\n");
   REQUIRE(start_location_regression(input) == EXIT_SUCCESS);
   REQUIRE(unit_properties_regression(input, dir) == EXIT_SUCCESS);
   return EXIT_SUCCESS;
}
