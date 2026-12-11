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

#ifndef _MINIMAP_H_
#define _MINIMAP_H_

typedef enum
{
   MINIMAP_BOTTOM_LEFT,
   MINIMAP_BOTTOM_RIGHT,
   MINIMAP_TOP_LEFT,
   MINIMAP_TOP_RIGHT,
   MINIMAP_CORNER_COUNT
} Minimap_Corner;

Eina_Bool minimap_add(Editor *ed);
void minimap_del(Editor *ed);
Eina_Bool minimap_update(Editor *ed, unsigned int x, unsigned int y);
void
minimap_render(Editor *ed,
               unsigned int  x,
               unsigned int  y,
               unsigned int  w,
               unsigned int  h);

Eina_Bool minimap_resize(Editor *ed);

void
minimap_render_unit(Editor *ed,
                    unsigned int  x,
                    unsigned int  y,
                    Pud_Unit      u);

void
minimap_view_move(Editor    *ed,
                  int        x,
                  int        y,
                  Eina_Bool  clicked);

void minimap_view_resize(Editor *ed, unsigned int w, unsigned int h);
void minimap_show(Editor *ed);
void minimap_menu_show(Editor *ed, int x, int y);
Eina_Bool minimap_reload(Editor *ed);

#ifdef WAR2EDIT_BUILD_TESTS
void minimap_test_click(Editor *ed, int x, int y);
void minimap_test_choose(Editor *ed, Minimap_Corner corner);
void minimap_test_toggle(Editor *ed);
#endif

unsigned char *
minimap_pixels_get(const Editor *ed,
                   int *width,
                   int *height);

#endif /* ! _MINIMAP_H_ */
