/**
 * @file lv_font.c
 *
 */

/*********************
 *      INCLUDES
 *********************/

#include "lv_font.h"
#include "gl_true_type.h"

extern const uint8_t System_Font[];
gl_font_t default_font;

const lv_font_size_t lv_font_tt = 16;

void initTTfont()
{
    stbtt_InitFont(&default_font, System_Font, 0);
}


/**
 * Return with the bitmap of a font.
 * @param font_p pointer to a font
 * @param letter a UNICODE character code
 * @return pointer to the bitmap of the letter
 */
const uint8_t * lv_font_get_glyph_bitmap(const lv_font_size_t font_size, uint32_t unicode_letter)
{
    static uint8_t buffer[130*130];
    static stbtt__bitmap bitmap;
    bitmap.pixels = buffer;

    float scale = stbtt_ScaleForPixelHeight(&default_font, font_size);
    int g1 = stbtt_FindGlyphIndex(&default_font, (int)unicode_letter);
    int x1, y1, x2, y2;
    stbtt_GetGlyphBitmapBoxSubpixel(&default_font, g1, scale, &x1, &y1, &x2, &y2);
    int w, h;
    w = x2 - x1 + 1;
    h = y2 - y1 + 1;
    stbtt_MakeGlyphBitmapSubpixel(&default_font, &bitmap, w, h, w, scale, g1);

    return buffer; /*Or NULL if not found*/
}

/**
 * Get the descriptor of a glyph
 * @param font_p pointer to font
 * @param dsc_out store the result descriptor here
 * @param letter a UNICODE letter code
 * @param letter_next the next letter after `letter`. Used for kerning
 * @return true: descriptor is successfully loaded into `dsc_out`.
 *         false: the letter was not found, no data is loaded to `dsc_out`
 */
bool lv_font_get_glyph_dsc(const lv_font_size_t font_size, lv_font_glyph_dsc_t * dsc_out, uint32_t unicode_letter,
                           uint32_t unicode_letter_next)
{
    if(unicode_letter < 0x20 ||
        unicode_letter == 0xf8ff || /*LV_SYMBOL_DUMMY*/
                                        unicode_letter == 0x200c) { /*ZERO WIDTH NON-JOINER*/
        dsc_out->box_w = 0;
        dsc_out->adv_w = 0;
        dsc_out->box_h = 0;                                /*height of the bitmap in [px]*/
        dsc_out->ofs_x = 0;                                           /*X offset of the bitmap in [pf]*/
        dsc_out->ofs_y = 0;                                           /*Y offset of the bitmap in [pf]*/
        dsc_out->bpp   = 8;
        dsc_out->is_placeholder = false;
        return true;
    }


    float scale = stbtt_ScaleForPixelHeight(&default_font, font_size);
    int g1 = stbtt_FindGlyphIndex(&default_font, (int)unicode_letter);
    int x1, y1, x2, y2;

    stbtt_GetGlyphBitmapBoxSubpixel(&default_font, g1, scale, &x1, &y1, &x2, &y2);
    int g2 = 0;
    if(unicode_letter_next != 0) {
        g2 = stbtt_FindGlyphIndex(&default_font, (int)unicode_letter_next);
    }
    int advw, lsb;
    stbtt_GetGlyphHMetrics(&default_font, g1, &advw, &lsb);
    int k = stbtt_GetGlyphKernAdvance(&default_font, g1, g2);
    dsc_out->adv_w = (uint16_t)floor((((float)advw + (float)k) * scale) +
                                      0.5f); /*Horizontal space required by the glyph in [px]*/

    dsc_out->adv_w = (uint16_t)floor((((float)advw + (float)k) * scale) +
                                      0.5f); /*Horizontal space required by the glyph in [px]*/
    dsc_out->box_w = (x2 - x1 + 1);                                /*width of the bitmap in [px]*/
    dsc_out->box_h = (y2 - y1 + 1);                                /*height of the bitmap in [px]*/
    dsc_out->ofs_x = x1;                                           /*X offset of the bitmap in [pf]*/
    dsc_out->ofs_y = -y2; /*Y offset of the bitmap measured from the as line*/
    dsc_out->bpp = 8;     /*Bits per pixel: 1/2/4/8*/
    dsc_out->is_placeholder = false;
    dsc_out->resolved_font = font_size;

    return true;          /*true: glyph found; false: glyph was not found*/
}

/**
 * Get the width of a glyph with kerning
 * @param font pointer to a font
 * @param letter a UNICODE letter
 * @param letter_next the next letter after `letter`. Used for kerning
 * @return the width of the glyph
 */
uint16_t lv_font_get_glyph_width(const lv_font_size_t font, uint32_t letter, uint32_t letter_next)
{
    lv_font_glyph_dsc_t g;
    lv_font_get_glyph_dsc(font, &g, letter, letter_next);
    return g.adv_w;
}


