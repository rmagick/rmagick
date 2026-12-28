/**
 * Draw class methods.
 *
 * Copyright (c) 2002 - 2009 Timothy P. Hunter
 * Copyright (c) 2009 -      Benjamin Thomas and Omer Bar-or
 * Copyright (c) 2009 -      RMagick contributors
 *
 * @file     rmdraw.cpp
 * @author   Tim Hunter
 */

#include "rmagick.h"
#include "float.h"
#include "ruby/ractor.h"

static void Draw_compact(void *drawptr);
static void Draw_mark(void *);
static void Draw_destroy(void *);
static size_t Draw_memsize(const void *);
static VALUE new_DrawOptions(void);
static VALUE get_type_metrics(int, VALUE *, VALUE, gvl_function_t);

#if defined(HAVE_RB_RACTOR_LOCAL_STORAGE_VALUE_NEWKEY)
static rb_ractor_local_key_t dummy_img_key;
#else
static VALUE dummy_img = Qnil;
#endif

const rb_data_type_t rm_draw_data_type = {
    "Magick::Draw",
    {
        Draw_mark,
        Draw_destroy,
        Draw_memsize,
        Draw_compact,
    },
    0, 0,
    RUBY_TYPED_FROZEN_SHAREABLE | RM_TYPED_FREE_IMMEDIATELY,
};


DEFINE_GVL_STUB4(BlobToImage, const ImageInfo *, const void *, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB4(ImageToBlob, const ImageInfo *, Image *, size_t *, ExceptionInfo *);
#if defined(IMAGEMAGICK_7)
DEFINE_GVL_STUB3(AnnotateImage, Image *, const DrawInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(DrawImage, Image *, const DrawInfo *, ExceptionInfo *);
DEFINE_GVL_STUB4(GetMultilineTypeMetrics, Image *, const DrawInfo *, TypeMetric *, ExceptionInfo *);
DEFINE_GVL_STUB4(GetTypeMetrics, Image *, const DrawInfo *, TypeMetric *, ExceptionInfo *);
#else
DEFINE_GVL_STUB2(AnnotateImage, Image *, const DrawInfo *);
DEFINE_GVL_STUB2(DrawImage, Image *, const DrawInfo *);
DEFINE_GVL_STUB3(GetMultilineTypeMetrics, Image *, const DrawInfo *, TypeMetric *);
DEFINE_GVL_STUB3(GetTypeMetrics, Image *, const DrawInfo *, TypeMetric *);
#endif


/**
 * Fetch the MagickDraw struct and ensure it has been initialized (draw->info != NULL).
 *
 * Draw_alloc() leaves draw->info NULL until #initialize runs, so a Draw obtained
 * via .allocate (or a subclass whose #initialize skips super) would otherwise
 * dereference a NULL DrawInfo and crash the process. Raise instead.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Draw object
 * @return the initialized MagickDraw struct
 * @throw RuntimeError if the Draw object has not been initialized
 */
static MagickDraw *
get_draw(VALUE self)
{
    MagickDraw *draw;

    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw);
    if (!draw->info)
    {
        rb_raise(rb_eRuntimeError, "%s has not been initialized", rb_obj_classname(self));
    }
    return draw;
}


/**
 * Get the MagickDraw struct of a Draw object for a method that changes it.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Draw object
 * @return the initialized MagickDraw struct
 * @throw FrozenError if the Draw object is frozen
 * @throw RuntimeError if a call in flight is using the Draw object
 */
static MagickDraw *
get_writable_draw(VALUE self)
{
    MagickDraw *draw;

    rb_check_frozen(self);
    draw = get_draw(self);
    rm_gvl_check_writable(self);
    return draw;
}


/**
 * Set the affine matrix from an {Magick::AffineMatrix}.
 *
 * @param matrix [Magick::AffineMatrix] the affine matrix
 * @return [Magick::AffineMatrix] the given matrix
 */
VALUE
Draw_affine_eq(VALUE self, VALUE matrix)
{
    MagickDraw *draw;
    AffineMatrix affine;

    get_writable_draw(self);
    Export_AffineMatrix(&affine, matrix);
    draw = get_writable_draw(self);
    draw->info->affine = affine;
    return matrix;
}


/**
 * Set the text alignment from an {Magick::AlignType}.
 *
 * @param align [Magick::AlignType] the text alignment
 * @return [Magick::AlignType] the given align
 */
VALUE
Draw_align_eq(VALUE self, VALUE align)
{
    MagickDraw *draw;

    draw = get_writable_draw(self);
    VALUE_TO_ENUM(align, draw->info->align, AlignType);
    return align;
}


/**
 * Set text decorate from an {Magick::DecorationType}.
 *
 * @param decorate [Magick::DecorationType] the decorate type
 * @return [Magick::DecorationType] the given decorate
 */
VALUE
Draw_decorate_eq(VALUE self, VALUE decorate)
{
    MagickDraw *draw;

    draw = get_writable_draw(self);
    VALUE_TO_ENUM(decorate, draw->info->decorate, DecorationType);
    return decorate;
}


/**
 * Set density.
 *
 * @param density [String] the density
 * @return [String] the given density
 */
VALUE
Draw_density_eq(VALUE self, VALUE density)
{
    MagickDraw *draw;
    char *value;

    get_writable_draw(self);
    value = StringValueCStr(density);
    draw = get_writable_draw(self);
    magick_clone_string(&draw->info->density, value);

    return density;
}


/**
 * Set text encoding.
 *
 * @param encoding [String] the encoding name
 * @return [String] the given encoding name
 */
VALUE
Draw_encoding_eq(VALUE self, VALUE encoding)
{
    MagickDraw *draw;
    char *value;

    get_writable_draw(self);
    value = StringValueCStr(encoding);
    draw = get_writable_draw(self);
    magick_clone_string(&draw->info->encoding, value);

    return encoding;
}


/**
 * Set fill color.
 *
 * @param fill [Magick::Pixel, String] the fill color
 * @return [Magick::Pixel, String] the given fill color
 */
VALUE
Draw_fill_eq(VALUE self, VALUE fill)
{
    MagickDraw *draw;
    PixelColor color;

    get_writable_draw(self);
    Color_to_PixelColor(&color, fill);
    draw = get_writable_draw(self);
    draw->info->fill = color;
    return fill;
}


/**
 * Call get_writable_draw under rb_protect.
 *
 * No Ruby usage (internal function)
 *
 * @param self this object
 * @return the MagickDraw struct
 */
static VALUE
writable_draw(VALUE self)
{
    return (VALUE)get_writable_draw(self);
}


/**
 * Set the fill or stroke pattern to a copy of an image.
 *
 * No Ruby usage (internal function)
 *
 * @param self this object
 * @param pattern the image or imagelist, or nil
 * @param stroke whether to set the stroke pattern instead of the fill pattern
 * @return the image the pattern was copied from, or nil
 */
static VALUE
set_pattern(VALUE self, VALUE pattern, bool stroke)
{
    MagickDraw *draw;
    Image *copy = NULL;
    Image **slot;
    int state;

    get_writable_draw(self);
    if (!NIL_P(pattern))
    {
        pattern = rm_cur_image(pattern);
        // Do not trace creation
        copy = rm_copy_image(rm_check_readable(pattern), pattern);
    }

    draw = (MagickDraw *)rb_protect(writable_draw, self, &state);
    if (state)
    {
        if (copy)
        {
            DestroyImage(copy);
        }
        rb_jump_tag(state);
    }

    // DestroyDrawInfo destroys the clone
    slot = stroke ? &draw->info->stroke_pattern : &draw->info->fill_pattern;
    if (*slot)
    {
        // Do not trace destruction
        DestroyImage(*slot);
    }
    *slot = copy;

    return pattern;
}


/**
 * Accept an image as a fill pattern.
 *
 * @param pattern [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *   imagelist, uses the current image.
 * @return [Magick::Image] the given pattern image
 * @see #stroke_pattern=
 * @see #tile=
 */
VALUE
Draw_fill_pattern_eq(VALUE self, VALUE pattern)
{
    return set_pattern(self, pattern, false);
}


/**
 * Set the font name.
 *
 * @param font [String] the font name
 * @return [String] the given font name
 */
VALUE
Draw_font_eq(VALUE self, VALUE font)
{
    MagickDraw *draw;
    char *value;

    get_writable_draw(self);
    value = StringValueCStr(font);
    draw = get_writable_draw(self);
    magick_clone_string(&draw->info->font, value);

    return font;
}


/**
 * Set the font family name.
 *
 * @param family [String] the font family name
 * @return [String] the given family name
 */
VALUE
Draw_font_family_eq(VALUE self, VALUE family)
{
    MagickDraw *draw;
    char *value;

    get_writable_draw(self);
    value = StringValueCStr(family);
    draw = get_writable_draw(self);
    magick_clone_string(&draw->info->family, value);

    return family;
}


/**
 * Set the stretch as spacing between text characters.
 *
 * @param stretch [Magick::StretchType] the stretch type
 * @return [Magick::StretchType] the given stretch type
 */
VALUE
Draw_font_stretch_eq(VALUE self, VALUE stretch)
{
    MagickDraw *draw;

    draw = get_writable_draw(self);
    VALUE_TO_ENUM(stretch, draw->info->stretch, StretchType);
    return stretch;
}


/**
 * Set font style.
 *
 * @param style [Magick::StyleType] the font style
 * @return [Magick::StyleType] the given font style
 */
VALUE
Draw_font_style_eq(VALUE self, VALUE style)
{
    MagickDraw *draw;

    draw = get_writable_draw(self);
    VALUE_TO_ENUM(style, draw->info->style, StyleType);
    return style;
}


/**
 * Set font weight.
 *
 * @param weight [Magick::WeightType, Integer] the font weight
 * @return [Magick::WeightType, Integer] the given font weight
 * @note The font weight can be one of the font weight constants or an integer between 100 and 900
 */
VALUE
Draw_font_weight_eq(VALUE self, VALUE weight)
{
    MagickDraw *draw;
    size_t w;

    draw = get_writable_draw(self);

    if (FIXNUM_P(weight))
    {
        w = FIX2INT(weight);
        if (w < 100 || w > 900)
        {
            rb_raise(rb_eArgError, "invalid font weight (%" RMIuSIZE " given)", w);
        }
        draw->info->weight = w;
    }
    else
    {
        VALUE_TO_ENUM(weight, w, WeightType);
        switch (w)
        {
            case AnyWeight:
                draw->info->weight = 0;
                break;
            case NormalWeight:
                draw->info->weight = 400;
                break;
            case BoldWeight:
                draw->info->weight = 700;
                break;
            case BolderWeight:
                if (draw->info->weight <= 800)
                    draw->info->weight += 100;
                break;
            case LighterWeight:
                if (draw->info->weight >= 100)
                    draw->info->weight -= 100;
                break;
            default:
                rb_raise(rb_eArgError, "unknown font weight");
                break;
        }
    }

    return weight;
}


/**
 * Set gravity to draw text.
 * Gravity affects text placement in bounding area according to rules:
 *
 * - +NorthWestGravity+  - text top-left corner placed at top-left
 * - +NorthGravity+      - text top-center placed at top-center
 * - +NorthEastGravity+  - text top-right corner placed at top-right
 * - +WestGravity+       - text left-center placed at left-center
 * - +CenterGravity+     - text center placed at center
 * - +EastGravity+       - text right-center placed at right-center
 * - +SouthWestGravity+  - text bottom-left placed at bottom-left
 * - +SouthGravity+      - text bottom-center placed at bottom-center
 * - +SouthEastGravity+  - text bottom-right placed at bottom-right
 *
 * @param grav [Magick::GravityType] this gravity type
 * @return [Magick::GravityType] the given gravity type
 */
VALUE
Draw_gravity_eq(VALUE self, VALUE grav)
{
    MagickDraw *draw;

    draw = get_writable_draw(self);
    VALUE_TO_ENUM(grav, draw->info->gravity, GravityType);

    return grav;
}


/**
 * Set kerning as spacing between two letters.
 *
 * @param kerning [Float] the kerning
 * @return [Float] the given kerning
 */
VALUE
Draw_kerning_eq(VALUE self, VALUE kerning)
{
    MagickDraw *draw;
    double value;

    get_writable_draw(self);
    value = NUM2DBL(kerning);
    draw = get_writable_draw(self);
    draw->info->kerning = value;
    return kerning;
}


/**
 * Set spacing between two lines.
 *
 * @param spacing [Float] the spacing
 * @return [Float] the given spacing
 */
VALUE
Draw_interline_spacing_eq(VALUE self, VALUE spacing)
{
    MagickDraw *draw;
    double value;

    get_writable_draw(self);
    value = NUM2DBL(spacing);
    draw = get_writable_draw(self);
    draw->info->interline_spacing = value;
    return spacing;
}


/**
 * Set spacing between two words.
 *
 * @param spacing [Float] the spacing
 * @return [Float] the given spacing
 */
VALUE
Draw_interword_spacing_eq(VALUE self, VALUE spacing)
{
    MagickDraw *draw;
    double value;

    get_writable_draw(self);
    value = NUM2DBL(spacing);
    draw = get_writable_draw(self);
    draw->info->interword_spacing = value;
    return spacing;
}


/**
 * Convert an image to a blob and the blob to a String.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Returns Qnil if there is no image
 *
 * @param image the Image to convert
 * @param owner the Draw object that holds image
 * @return Ruby string representation of image
 * @see str_to_image
 */
static VALUE
image_to_str(Image *image, VALUE owner)
{
    VALUE dimg = Qnil;

    if (image)
    {
        unsigned char *blob;
        size_t length;
        Info *info;
        ExceptionInfo *exception;
        Image *copy;

        // Writing the pattern changes it, and a frozen Draw may be shared with
        // other Ractors.
        copy = rm_copy_image(image, owner);
        info = CloneImageInfo(NULL);
        exception = AcquireExceptionInfo();
        DECLARE_GVL_CALL(call, ImageToBlob, info, copy, &length, exception);
        blob = call.keep_thread().destroy(copy).release(info).release(exception).free_result().run<unsigned char *>();
        DestroyImage(copy);
        DestroyImageInfo(info);
        if (blob && exception->severity >= ErrorException)
        {
            magick_free((void*)blob);
            blob = NULL;
            length = 0;
        }
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
        dimg = rb_str_new((char *)blob, (long)length);
        magick_free((void*)blob);
    }

    RB_GC_GUARD(dimg);

    return dimg;
}


/**
 * Undo the image_to_str, above.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Returns NULL if the argument is Qnil
 *
 * @param str the Ruby string to convert
 * @return Image represented by str
 * @see image_to_str
 */
static
Image *str_to_image(VALUE str)
{
    Image *image = NULL;

    if (str != Qnil)
    {
        Info *info;
        ExceptionInfo *exception;

        StringValue(str);

        info = CloneImageInfo(NULL);
        exception = AcquireExceptionInfo();
        DECLARE_GVL_CALL(call, BlobToImage, info, RSTRING_PTR(str), (size_t)RSTRING_LEN(str), exception);
        image = call.keep_thread().release(info).release(exception).run<Image *>();
        DestroyImageInfo(info);
        rm_check_exception(exception, image, DestroyOnError);
        DestroyExceptionInfo(exception);
        image = rm_first_image(image);
    }

    RB_GC_GUARD(str);

    return image;
}


/**
 * Copy the primitives of a Draw so that changing the copy leaves the Draw alone.
 *
 * No Ruby usage (internal function)
 *
 * @param primitives the primitives, or 0 if there are none
 * @return a copy of the String, or primitives itself if it is not a String
 */
static VALUE
copy_primitives(VALUE primitives)
{
    return RB_TYPE_P(primitives, T_STRING) ? rb_str_dup(primitives) : primitives;
}


/**
 * Dump custom marshal for Draw objects.
 *
 * - Instead of trying to replicate Ruby's support for cross-system
 *   marshalling, exploit it. Convert the Draw fields to Ruby objects and
 *   store them in a hash. Let Ruby marshal the hash.
 * - Commented out code that dumps/loads fields that are used internally by
 *   ImageMagick and shouldn't be marshaled. I left the code as placeholders
 *   so I'll know which fields have been deliberately omitted.
 *
 * @return [Hash] the marshalled object
 * @todo Handle gradients when christy gets the new gradient support added (23Dec08)
 */
VALUE
Draw_marshal_dump(VALUE self)
{
    MagickDraw *draw;
    VALUE ddraw;

    draw = get_draw(self);

    // Raise an exception if the Draw has a non-NULL gradient or element_reference field
    if (draw->info->element_reference.type != UndefinedReference
        || draw->info->gradient.type != UndefinedGradient)
    {
        rb_raise(rb_eTypeError, "can't dump gradient definition");
    }

    ddraw = rb_hash_new();

    rb_hash_aset(ddraw, CSTR2SYM("affine"), Import_AffineMatrix(&draw->info->affine));
    rb_hash_aset(ddraw, CSTR2SYM("gravity"), INT2FIX(draw->info->gravity));
    rb_hash_aset(ddraw, CSTR2SYM("fill"), Pixel_from_PixelColor(&draw->info->fill));
    rb_hash_aset(ddraw, CSTR2SYM("stroke"), Pixel_from_PixelColor(&draw->info->stroke));
    rb_hash_aset(ddraw, CSTR2SYM("stroke_width"), rb_float_new(draw->info->stroke_width));
    rb_hash_aset(ddraw, CSTR2SYM("fill_pattern"), image_to_str(draw->info->fill_pattern, self));
    rb_hash_aset(ddraw, CSTR2SYM("stroke_pattern"), image_to_str(draw->info->stroke_pattern, self));
    rb_hash_aset(ddraw, CSTR2SYM("stroke_antialias"), draw->info->stroke_antialias ? Qtrue : Qfalse);
    rb_hash_aset(ddraw, CSTR2SYM("text_antialias"), draw->info->text_antialias ? Qtrue : Qfalse);
    rb_hash_aset(ddraw, CSTR2SYM("decorate"), INT2FIX(draw->info->decorate));
    rb_hash_aset(ddraw, CSTR2SYM("font"), MAGICK_STRING_TO_OBJ(draw->info->font));
    rb_hash_aset(ddraw, CSTR2SYM("family"), MAGICK_STRING_TO_OBJ(draw->info->family));
    rb_hash_aset(ddraw, CSTR2SYM("style"), INT2FIX(draw->info->style));
    rb_hash_aset(ddraw, CSTR2SYM("stretch"), INT2FIX(draw->info->stretch));
    rb_hash_aset(ddraw, CSTR2SYM("weight"), ULONG2NUM(draw->info->weight));
    rb_hash_aset(ddraw, CSTR2SYM("encoding"), MAGICK_STRING_TO_OBJ(draw->info->encoding));
    rb_hash_aset(ddraw, CSTR2SYM("pointsize"), rb_float_new(draw->info->pointsize));
    rb_hash_aset(ddraw, CSTR2SYM("density"), MAGICK_STRING_TO_OBJ(draw->info->density));
    rb_hash_aset(ddraw, CSTR2SYM("align"), INT2FIX(draw->info->align));
    rb_hash_aset(ddraw, CSTR2SYM("undercolor"), Pixel_from_PixelColor(&draw->info->undercolor));
    rb_hash_aset(ddraw, CSTR2SYM("clip_units"), INT2FIX(draw->info->clip_units));
#if defined(IMAGEMAGICK_7)
    rb_hash_aset(ddraw, CSTR2SYM("alpha"), QUANTUM2NUM(draw->info->alpha));
#else
    rb_hash_aset(ddraw, CSTR2SYM("opacity"), QUANTUM2NUM(draw->info->opacity));
#endif
    rb_hash_aset(ddraw, CSTR2SYM("kerning"), rb_float_new(draw->info->kerning));
    rb_hash_aset(ddraw, CSTR2SYM("interword_spacing"), rb_float_new(draw->info->interword_spacing));
    rb_hash_aset(ddraw, CSTR2SYM("interline_spacing"), rb_float_new(draw->info->interline_spacing));

    // Non-DrawInfo fields
    rb_hash_aset(ddraw, CSTR2SYM("primitives"), copy_primitives(draw->primitives));

    return ddraw;
}


/**
 * Replace a string of a DrawInfo with a dumped value.
 *
 * No Ruby usage (internal function)
 *
 * @param field the string to replace
 * @param obj the dumped value, or nil for no string
 */
static void
load_string(char **field, VALUE obj)
{
    if (NIL_P(obj))
    {
        magick_clone_string(field, NULL);
    }
    else
    {
        VALUE str = rb_String(obj);
        magick_clone_string(field, StringValueCStr(str));
        RB_GC_GUARD(str);
    }
}


/**
 * Move the values that Draw#marshal_load loads from one DrawInfo to another.
 *
 * No Ruby usage (internal function)
 *
 * @param info the DrawInfo of the Draw
 * @param loaded the loaded values, which get the old strings and patterns of info
 */
static void
move_loaded_values(DrawInfo *info, DrawInfo *loaded)
{
    std::swap(info->geometry, loaded->geometry);
    info->affine = loaded->affine;
    info->gravity = loaded->gravity;
    info->fill = loaded->fill;
    info->stroke = loaded->stroke;
    info->stroke_width = loaded->stroke_width;
    std::swap(info->fill_pattern, loaded->fill_pattern);
    std::swap(info->stroke_pattern, loaded->stroke_pattern);
    info->stroke_antialias = loaded->stroke_antialias;
    info->text_antialias = loaded->text_antialias;
    info->decorate = loaded->decorate;
    std::swap(info->font, loaded->font);
    std::swap(info->family, loaded->family);
    info->style = loaded->style;
    info->stretch = loaded->stretch;
    info->weight = loaded->weight;
    std::swap(info->encoding, loaded->encoding);
    info->pointsize = loaded->pointsize;
    std::swap(info->density, loaded->density);
    info->align = loaded->align;
    info->undercolor = loaded->undercolor;
    info->clip_units = loaded->clip_units;
#if defined(IMAGEMAGICK_7)
    info->alpha = loaded->alpha;
#else
    info->opacity = loaded->opacity;
#endif
    info->kerning = loaded->kerning;
    info->interword_spacing = loaded->interword_spacing;
    info->interline_spacing = loaded->interline_spacing;
}


/**
 * Load the marshalled object
 *
 * @param ddraw [Hash] the marshalled object
 * @return [Magick::Draw] self, once marshalled
 */
VALUE
Draw_marshal_load(VALUE self, VALUE ddraw)
{
    MagickDraw *draw, *loaded;
    DrawInfo *info;
    VALUE loaded_obj, primitives, val;
    bool has_interline_spacing;

    rb_check_frozen(self);
    rm_gvl_check_writable(self);
    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw);

    Check_Type(ddraw, T_HASH);

    loaded_obj = DrawOptions_alloc(Class_DrawOptions);
    TypedData_Get_Struct(loaded_obj, MagickDraw, &rm_draw_data_type, loaded);
    loaded->info = CloneDrawInfo(NULL, (DrawInfo *) NULL);
    if (!loaded->info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    info = loaded->info;

    load_string(&info->geometry, rb_hash_aref(ddraw, CSTR2SYM("geometry")));

    val = rb_hash_aref(ddraw, CSTR2SYM("affine"));
    Export_AffineMatrix(&info->affine, val);

    info->gravity = (GravityType) FIX2INT(rb_hash_aref(ddraw, CSTR2SYM("gravity")));

    val = rb_hash_aref(ddraw, CSTR2SYM("fill"));
    Color_to_PixelColor(&info->fill, val);

    val = rb_hash_aref(ddraw, CSTR2SYM("stroke"));
    Color_to_PixelColor(&info->stroke, val);

    info->stroke_width = NUM2DBL(rb_hash_aref(ddraw, CSTR2SYM("stroke_width")));
    info->fill_pattern = str_to_image(rb_hash_aref(ddraw, CSTR2SYM("fill_pattern")));
    info->stroke_pattern = str_to_image(rb_hash_aref(ddraw, CSTR2SYM("stroke_pattern")));
    info->stroke_antialias = (MagickBooleanType)RTEST(rb_hash_aref(ddraw, CSTR2SYM("stroke_antialias")));
    info->text_antialias = (MagickBooleanType)RTEST(rb_hash_aref(ddraw, CSTR2SYM("text_antialias")));
    info->decorate = (DecorationType) FIX2INT(rb_hash_aref(ddraw, CSTR2SYM("decorate")));
    load_string(&info->font, rb_hash_aref(ddraw, CSTR2SYM("font")));
    load_string(&info->family, rb_hash_aref(ddraw, CSTR2SYM("family")));

    info->style = (StyleType) FIX2INT(rb_hash_aref(ddraw, CSTR2SYM("style")));
    info->stretch = (StretchType) FIX2INT(rb_hash_aref(ddraw, CSTR2SYM("stretch")));
    info->weight = NUM2ULONG(rb_hash_aref(ddraw, CSTR2SYM("weight")));
    load_string(&info->encoding, rb_hash_aref(ddraw, CSTR2SYM("encoding")));
    info->pointsize = NUM2DBL(rb_hash_aref(ddraw, CSTR2SYM("pointsize")));
    load_string(&info->density, rb_hash_aref(ddraw, CSTR2SYM("density")));
    info->align = (AlignType) FIX2INT(rb_hash_aref(ddraw, CSTR2SYM("align")));

    val = rb_hash_aref(ddraw, CSTR2SYM("undercolor"));
    Color_to_PixelColor(&info->undercolor, val);

    info->clip_units = (ClipPathUnits)FIX2INT(rb_hash_aref(ddraw, CSTR2SYM("clip_units")));
#if defined(IMAGEMAGICK_7)
    info->alpha = APP2QUANTUM(rb_hash_aref(ddraw, CSTR2SYM("alpha")));
#else
    info->opacity = APP2QUANTUM(rb_hash_aref(ddraw, CSTR2SYM("opacity")));
#endif
    info->kerning = NUM2DBL(rb_hash_aref(ddraw, CSTR2SYM("kerning")));
    info->interword_spacing = NUM2DBL(rb_hash_aref(ddraw, CSTR2SYM("interword_spacing")));
    val = rb_hash_lookup2(ddraw, CSTR2SYM("interline_spacing"), Qundef);
    has_interline_spacing = val != Qundef;
    if (has_interline_spacing)
    {
        info->interline_spacing = NUM2DBL(val);
    }

    primitives = copy_primitives(rb_hash_aref(ddraw, CSTR2SYM("primitives")));

    // Converting the values runs Ruby code, and loading a pattern releases
    // the GVL, so other code can freeze self or start a call that uses it.
    rb_check_frozen(self);
    rm_gvl_check_writable(self);
    if (draw->info)
    {
        if (!has_interline_spacing)
        {
            info->interline_spacing = draw->info->interline_spacing;
        }
        move_loaded_values(draw->info, info);
        DestroyDrawInfo(info);
    }
    else
    {
        draw->info = info;
    }
    loaded->info = NULL;
    draw->primitives = primitives;

    RB_GC_GUARD(loaded_obj);
    RB_GC_GUARD(primitives);
    RB_GC_GUARD(val);

    return self;
}


/**
 * Set point size to draw text.
 *
 * @param pointsize [Float] the pointsize
 * @return [Float] the given pointsize
 */
VALUE
Draw_pointsize_eq(VALUE self, VALUE pointsize)
{
    MagickDraw *draw;
    double value;

    get_writable_draw(self);
    value = NUM2DBL(pointsize);
    draw = get_writable_draw(self);
    draw->info->pointsize = value;
    return pointsize;
}


/**
 * Set rotation. The argument should be in degrees.
 *
 * @param deg [Float] the number of degrees
 * @return [Float] the given degrees
 */
VALUE
Draw_rotation_eq(VALUE self, VALUE deg)
{
    MagickDraw *draw;
    double degrees;
    AffineMatrix affine, current;

    get_writable_draw(self);
    degrees = NUM2DBL(deg);
    draw = get_writable_draw(self);

    if (fabs(degrees) > DBL_EPSILON)
    {
        current   = draw->info->affine;
        affine.sx = cos(DegreesToRadians(fmod(degrees, 360.0)));
        affine.rx = sin(DegreesToRadians(fmod(degrees, 360.0)));
        affine.tx = 0.0;
        affine.ry = (-sin(DegreesToRadians(fmod(degrees, 360.0))));
        affine.sy = cos(DegreesToRadians(fmod(degrees, 360.0)));
        affine.ty = 0.0;

        draw->info->affine.sx = current.sx*affine.sx+current.ry*affine.rx;
        draw->info->affine.rx = current.rx*affine.sx+current.sy*affine.rx;
        draw->info->affine.ry = current.sx*affine.ry+current.ry*affine.sy;
        draw->info->affine.sy = current.rx*affine.ry+current.sy*affine.sy;
        draw->info->affine.tx = current.sx*affine.tx+current.ry*affine.ty+current.tx;
    }

    return deg;
}


/**
 * Set stroke.
 *
 * @param stroke [Magick::Pixel, String] the stroke
 * @return [Magick::Pixel, String] the given stroke
 */
VALUE
Draw_stroke_eq(VALUE self, VALUE stroke)
{
    MagickDraw *draw;
    PixelColor color;

    get_writable_draw(self);
    Color_to_PixelColor(&color, stroke);
    draw = get_writable_draw(self);
    draw->info->stroke = color;
    return stroke;
}


/**
 * Accept an image as a stroke pattern.
 *
 * @param pattern [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *   imagelist, uses the current image.
 * @return [Magick::Image] the given pattern
 * @see #fill_pattern
 */
VALUE
Draw_stroke_pattern_eq(VALUE self, VALUE pattern)
{
    return set_pattern(self, pattern, true);
}


/**
 * Set stroke width.
 *
 * @param stroke_width [Float] the stroke width
 * @return [Float] the given stroke width
 */
VALUE
Draw_stroke_width_eq(VALUE self, VALUE stroke_width)
{
    MagickDraw *draw;
    double value;

    get_writable_draw(self);
    value = NUM2DBL(stroke_width);
    draw = get_writable_draw(self);
    draw->info->stroke_width = value;
    return stroke_width;
}


/**
 * Set whether to enable text antialias.
 *
 * @param text_antialias [Boolean] true if enable text antialias
 * @return [Boolean] the given value
 */
VALUE
Draw_text_antialias_eq(VALUE self, VALUE text_antialias)
{
    MagickDraw *draw;

    draw = get_writable_draw(self);
    draw->info->text_antialias = (MagickBooleanType) RTEST(text_antialias);
    return text_antialias;
}


/**
 * Accept an image as a fill pattern. This is alias of {Draw#fill_pattern=}.
 *
 * @param image [Magick::Image] the image to tile
 * @return [Magick::Image] the given image
 */
VALUE
Draw_tile_eq(VALUE self, VALUE image)
{
    return Draw_fill_pattern_eq(self, image);
}


/**
 * Set undercolor.
 *
 * @param undercolor [Magick::Pixel, String] the undercolor
 * @return [Magick::Pixel, String] the given undercolor
 */
VALUE
Draw_undercolor_eq(VALUE self, VALUE undercolor)
{
    MagickDraw *draw;
    PixelColor color;

    get_writable_draw(self);
    Color_to_PixelColor(&color, undercolor);
    draw = get_writable_draw(self);
    draw->info->undercolor = color;
    return undercolor;
}


struct Draw_annotate_args
{
    VALUE self;
    VALUE image_arg;
    VALUE width_arg;
    VALUE height_arg;
    VALUE x_arg;
    VALUE y_arg;
    VALUE text;
    MagickDraw *draw;
    AffineMatrix keep;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
};


// A DrawInfo whose patterns to copy, and an object that the caller uses after
// the copies
struct CopyPatterns_Args
{
    DrawInfo *info;
    VALUE held;
};


// Give a pattern that CloneDrawInfo shared a pixel cache of its own
static void
copy_pattern(Image **pattern, VALUE held)
{
    if (*pattern)
    {
        Image *copy = rm_copy_image(*pattern, Qnil, held);

        DestroyImage(*pattern);
        *pattern = copy;
    }
}


static VALUE
copy_patterns(VALUE arg)
{
    struct CopyPatterns_Args *args = (struct CopyPatterns_Args *)arg;

    copy_pattern(&args->info->fill_pattern, args->held);
    copy_pattern(&args->info->stroke_pattern, args->held);
    return Qnil;
}


// Copy the DrawInfo of a Draw for a call that draws. A frozen Draw may be
// shared with other Ractors, whose calls would read the pixel cache of a
// pattern through its default nexus at once.
static DrawInfo *
clone_draw_info(VALUE self, const MagickDraw *draw, VALUE image_arg)
{
    DrawInfo *info = CloneDrawInfo(NULL, draw->info);
    int state = 0;

    if (OBJ_FROZEN(self))
    {
        struct CopyPatterns_Args args = { info, image_arg };

        rb_protect(copy_patterns, (VALUE)&args, &state);
        if (state)
        {
            DestroyDrawInfo(info);
            rb_jump_tag(state);
        }
    }
    return info;
}


// Mark a Draw for a call. The copy of its DrawInfo shares the pixel caches of
// its patterns, which ImageMagick reads through a working area that only one
// call can use, so a call that may use them takes the Draw for itself.
static rm_gvl_call &
mark_draw(rm_gvl_call &call, VALUE obj, const MagickDraw *draw)
{
    if (draw->info->fill_pattern || draw->info->stroke_pattern)
    {
        return call.update(obj);
    }
    return call.read(obj);
}


// Change back the affine matrix that the block of Draw#annotate may have changed
static void
restore_affine(struct Draw_annotate_args *annotate)
{
    if (memcmp(&annotate->draw->info->affine, &annotate->keep, sizeof(annotate->keep)) != 0)
    {
        annotate->draw->info->affine = annotate->keep;
    }
}


/**
 * Release what annotate_body acquired and restore the affine matrix.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the annotate arguments
 * @return nil
 * @see Draw_annotate
 */
static VALUE
annotate_ensure(VALUE arg)
{
    struct Draw_annotate_args *annotate = (struct Draw_annotate_args *)arg;

    restore_affine(annotate);

#if defined(IMAGEMAGICK_7)
    if (annotate->exception)
    {
        DestroyExceptionInfo(annotate->exception);
        annotate->exception = NULL;
    }
#endif

    return Qnil;
}


/**
 * Annotate the image.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the annotate arguments
 * @return self
 * @see Draw_annotate
 */
static VALUE
annotate_body(VALUE arg)
{
    struct Draw_annotate_args *annotate = (struct Draw_annotate_args *)arg;
    MagickDraw *draw = annotate->draw;
    Image *image;
    DrawInfo *info;
    unsigned long width, height;
    long x, y;
    char geometry_str[100];
    char *embed_text;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    // If we have an optional parm block, pass self to it,
    // allowing the app a chance to modify the object's attributes
    if (rb_block_given_p())
    {
        rb_yield(annotate->self);
    }

    width  = NUM2ULONG(annotate->width_arg);
    height = NUM2ULONG(annotate->height_arg);
    x      = NUM2LONG(annotate->x_arg);
    y      = NUM2LONG(annotate->y_arg);

    if (width == 0 && height == 0)
    {
        snprintf(geometry_str, sizeof(geometry_str), "%+ld%+ld", x, y);
    }

    // WxH is non-zero
    else
    {
        snprintf(geometry_str, sizeof(geometry_str), "%lux%lu%+ld%+ld", width, height, x, y);
    }

    // Store in the MagickDraw struct. The text is drawn as given: it is not run
    // through InterpretImageProperties(), so a `%[...]` or `%x` escape in it is
    // not expanded. Everything those escapes provide is available directly from
    // Ruby -- Image#columns, Image#filename, Image#artifact and so on.
    annotate->text = rb_str_new_frozen(StringValue(annotate->text));
    embed_text = StringValueCStr(annotate->text);
    image = rm_check_frozen(annotate->image_arg);
    rm_gvl_check_readable(annotate->self);

    info = clone_draw_info(annotate->self, draw, annotate->image_arg);
    restore_affine(annotate);
    magick_clone_string(&info->geometry, geometry_str);
    magick_clone_string(&info->text, embed_text);

#if defined(IMAGEMAGICK_7)
    annotate->exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, AnnotateImage, image, info, annotate->exception);
#else
    DECLARE_GVL_CALL(call, AnnotateImage, image, info);
#endif
    mark_draw(call.update(annotate->image_arg), annotate->self, draw).release(info).run<void>();
    DestroyDrawInfo(info);

#if defined(IMAGEMAGICK_7)
    exception = annotate->exception;
    annotate->exception = NULL;

    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    rm_check_image_exception(image, RetainOnError);
#endif

    return annotate->self;
}


/**
 * Annotates an image with text.
 *
 * - The optional block is called with this Draw object as its argument, and
 *   can set its attributes.
 * - If the image has a page, for example because it was cropped before, the
 *   text is not positioned relative to the image. Reset the page to avoid this.
 *
 * @param image_arg [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *   imagelist, uses the current image.
 * @param width_arg [Numeric] the width
 * @param height_arg [Numeric] the height
 * @param x_arg [Numeric] x position
 * @param y_arg [Numeric] y position
 * @param text [String] the annotation text
 * @return [Magick::Draw] self
 */
VALUE Draw_annotate(
                   VALUE self,
                   VALUE image_arg,
                   VALUE width_arg,
                   VALUE height_arg,
                   VALUE x_arg,
                   VALUE y_arg,
                   VALUE text)
{
    struct Draw_annotate_args annotate;

    // Save the affine matrix in case it is modified by
    // Draw#rotation=
    annotate.draw = get_draw(self);
    rm_gvl_check_readable(self);
    annotate.keep = annotate.draw->info->affine;

    annotate.self       = self;
    annotate.image_arg  = rm_cur_image(image_arg);
    annotate.width_arg  = width_arg;
    annotate.height_arg = height_arg;
    annotate.x_arg      = x_arg;
    annotate.y_arg      = y_arg;
    annotate.text       = text;
#if defined(IMAGEMAGICK_7)
    annotate.exception  = NULL;
#endif

    rm_check_frozen(annotate.image_arg);

    return rb_ensure(annotate_body, (VALUE)&annotate, annotate_ensure, (VALUE)&annotate);
}




/**
 * Draw the image.
 *
 * @overload composite(x, y, width, height, image)
 *   @param x [Numeric] x position
 *   @param y [Numeric] y position
 *   @param width [Numeric] the width
 *   @param height [Numeric] the height
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *
 * @overload composite(x, y, width, height, image, composite_op = Magick::OverCompositeOp)
 *   - The "image" argument can be either an ImageList object or an Image
 *     argument.
 *   @param x [Numeric] x position
 *   @param y [Numeric] y position
 *   @param width [Numeric] the width
 *   @param height [Numeric] the height
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param composite_op [Magick::CompositeOperator] the operator
 *
 * @return [Magick::Draw] self
 */
VALUE
Draw_composite(int argc, VALUE *argv, VALUE self)
{
    MagickDraw *draw;
    const char *op;
    double x, y, width, height;
    CompositeOperator composite_op;
    VALUE image;
    Image *comp_img;
    struct TmpFile_Name *tmpfile_name;
    char name[MaxTextExtent];
    // Buffer for "image" primitive
    char primitive[MaxTextExtent];

    if (argc < 5 || argc > 6)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 5 or 6)", argc);
    }

    // Retrieve the image to composite
    image = rm_cur_image(argv[4]);
    comp_img = rm_check_readable(image);

    x = NUM2DBL(argv[0]);
    y = NUM2DBL(argv[1]);
    width  = NUM2DBL(argv[2]);
    height = NUM2DBL(argv[3]);

    composite_op = OverCompositeOp;
    if (argc == 6)
    {
        VALUE_TO_ENUM(argv[5], composite_op, CompositeOperator);
    }

    op = CommandOptionToMnemonic(MagickComposeOptions, composite_op);
    if (rm_strcasecmp("Unrecognized", op) == 0)
    {
        rb_raise(rb_eArgError, "unknown composite operator (%d)", composite_op);
    }

    rb_check_frozen(self);
    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw);
    comp_img = rm_check_readable(image);

    // Create a temp copy of the composite image
    rm_write_temp_image(comp_img, name, sizeof(name));

    // Add the temp filename to the filename array.
    // Use Magick storage since we need to keep the list around
    // until the last Draw object that refers to it is freed.
    tmpfile_name = (struct TmpFile_Name *)magick_malloc(sizeof(struct TmpFile_Name) + rm_strnlen_s(name, sizeof(name)));
    strcpy(tmpfile_name->name, name);
    tmpfile_name->refs = 1;
    tmpfile_name->next = draw->tmpfile_ary;
    draw->tmpfile_ary = tmpfile_name;

    // Form the drawing primitive
    snprintf(primitive, sizeof(primitive), "image %s %g,%g,%g,%g '%s'", op, x, y, width, height, name);


    // Send "primitive" to self.
    rb_funcall(self, rb_intern("primitive"), 1, rb_str_new2(primitive));

    RB_GC_GUARD(image);

    return self;
}


/**
 * Execute the stored drawing primitives on the current image.
 *
 * @param image_arg [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *   imagelist, uses the current image.
 * @return [Magick::Draw] self
 */
VALUE
Draw_draw(VALUE self, VALUE image_arg)
{
    MagickDraw *draw;
    Image *image;
    DrawInfo *info;
    VALUE primitives;
    char *primitive;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image_arg = rm_cur_image(image_arg);
    image = rm_check_frozen(image_arg);

    draw = get_draw(self);
    rm_gvl_check_readable(self);
    if (draw->primitives == 0)
    {
        rb_raise(rb_eArgError, "nothing to draw");
    }
    primitive = StringValueCStr(draw->primitives);
    // clone_draw_info can start a compaction, which moves the string unless the C stack refers to it.
    primitives = draw->primitives;

    info = clone_draw_info(self, draw, image_arg);
    magick_clone_string(&info->primitive, primitive);
    RB_GC_GUARD(primitives);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, DrawImage, image, info, exception);
    call.release(exception);
#else
    DECLARE_GVL_CALL(call, DrawImage, image, info);
#endif
    mark_draw(call.update(image_arg), self, draw).release(info).run<void>();
    DestroyDrawInfo(info);

#if defined(IMAGEMAGICK_7)
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    rm_check_image_exception(image, RetainOnError);
#endif

    return self;
}




/**
 * Returns measurements for a given font and text string.
 *
 * - If the image argument has been omitted, use a dummy image.
 * - The text is measured as given. % sequences are not interpreted.
 *
 * @overload get_type_metrics(text)
 *   @param text [String] The string to be rendered.
 *
 * @overload get_type_metrics(image, text)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param text [String] The string to be rendered.
 *
 * @return [Magick::TypeMetric] The information for a specific string if rendered on an image.
 */
VALUE
Draw_get_type_metrics(
                     int argc,
                     VALUE *argv,
                     VALUE self)
{
    return get_type_metrics(argc, argv, self, GVL_FUNC(GetTypeMetrics));
}


/**
 * Returns measurements for a given font and text string.
 *
 * - If the image argument has been omitted, use a dummy image.
 * - The text is measured as given. % sequences are not interpreted.
 *
 * @overload get_multiline_type_metrics(text)
 *   @param text [String] The string to be rendered.
 *
 * @overload Draw#get_multiline_type_metrics(image, text)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param text [String] The string to be rendered.
 *
 * @return [Magick::TypeMetric] The information for a specific string if rendered on an image.
 */
VALUE
Draw_get_multiline_type_metrics(
                               int argc,
                               VALUE *argv,
                               VALUE self)
{
    return get_type_metrics(argc, argv, self, GVL_FUNC(GetMultilineTypeMetrics));
}


/**
 * Release a reference to a list of temporary images, and delete the images
 * that no other Draw object refers to.
 *
 * No Ruby usage (internal function)
 *
 * @param tmpfile_name the first entry of the list
 */
static void
release_tmpfiles(struct TmpFile_Name *tmpfile_name)
{
    while (tmpfile_name && --tmpfile_name->refs == 0)
    {
        struct TmpFile_Name *next = tmpfile_name->next;

        rm_delete_temp_image(tmpfile_name->name);
        magick_free(tmpfile_name);
        tmpfile_name = next;
    }
}


/**
 * Replace the DrawInfo of a Draw with another one.
 *
 * - A setter can keep a pointer into the DrawInfo while it calls Ruby code,
 *   so the DrawInfo keeps its address and takes the contents of info.
 *
 * No Ruby usage (internal function)
 *
 * @param draw the MagickDraw struct
 * @param info the new DrawInfo, which this function destroys or keeps
 */
static void
replace_draw_info(MagickDraw *draw, DrawInfo *info)
{
    if (draw->info)
    {
        std::swap(*draw->info, *info);
        DestroyDrawInfo(info);
    }
    else
    {
        draw->info = info;
    }
}


/**
 * Initialize clone, dup methods.
 *
 * @param orig the original object
 * @return [Magick::Draw] self
 */
VALUE Draw_init_copy(VALUE self, VALUE orig)
{
    MagickDraw *copy, *original;
    DrawInfo *info;
    struct TmpFile_Name *tmpfile_ary;
    int state = 0;

    if (!rm_check_init_copy(self, orig))
    {
        return self;
    }
    rm_gvl_check_writable(self);
    rm_gvl_check_readable(orig);
    TypedData_Get_Struct(orig, MagickDraw, &rm_draw_data_type, original);
    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, copy);

    info = CloneDrawInfo(NULL, original->info);
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    struct CopyPatterns_Args args = { info, orig };
    rb_protect(copy_patterns, (VALUE)&args, &state);
    if (state)
    {
        DestroyDrawInfo(info);
        rb_jump_tag(state);
    }
    // Copying the patterns releases the GVL, so other code can freeze self or
    // start a call that uses it meanwhile.
    if (OBJ_FROZEN(self) || rm_gvl_in_use(self))
    {
        DestroyDrawInfo(info);
        rb_check_frozen(self);
        rm_gvl_check_writable(self);
    }
    replace_draw_info(copy, info);
    copy->shadow_color = original->shadow_color;

    copy->primitives = copy_primitives(original->primitives);

    tmpfile_ary = copy->tmpfile_ary;
    copy->tmpfile_ary = original->tmpfile_ary;
    if (copy->tmpfile_ary)
    {
        copy->tmpfile_ary->refs++;
    }
    release_tmpfiles(tmpfile_ary);

    return self;
}


/**
 * Initialize Draw object.
 *
 * @return [Magick::Draw] self
 */
VALUE
Draw_initialize(VALUE self)
{
    MagickDraw *draw, *draw_options;
    VALUE options;

    rb_check_frozen(self);
    rm_gvl_check_writable(self);
    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw);

    options = new_DrawOptions();
    TypedData_Get_Struct(options, MagickDraw, &rm_draw_data_type, draw_options);
    // The block of Draw.new runs in new_DrawOptions.
    rb_check_frozen(self);
    rm_gvl_check_writable(self);
    replace_draw_info(draw, draw_options->info);
    draw_options->info = NULL;

    RB_GC_GUARD(options);

    return self;
}


/**
 * Display the primitives.
 *
 * @return [String] the draw primitives or the Ruby string "(no primitives defined)"
 *   if they are not defined
 */
VALUE
Draw_inspect(VALUE self)
{
    MagickDraw *draw;

    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw);
    return draw->primitives ? copy_primitives(draw->primitives) : rb_str_new2("(no primitives defined)");
}


/**
 * Create a new Draw object.
 *
 * @return [Magick::Draw] a new Draw object
 */
VALUE Draw_alloc(VALUE klass)
{
    MagickDraw *draw;
    VALUE draw_obj;

    draw = ZALLOC(MagickDraw);
    draw_obj = TypedData_Wrap_Struct(klass, &rm_draw_data_type, draw);

    RB_GC_GUARD(draw_obj);

    return draw_obj;
}


/**
 * Add a drawing primitive to the list of primitives in the Draw object.
 *
 * @param primitive [String] the primitive to add
 * @return [Magick::Draw] self
 */
VALUE
Draw_primitive(VALUE self, VALUE primitive)
{
    MagickDraw *draw;

    rb_check_frozen(self);
    StringValue(primitive);
    rb_check_frozen(self);
    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw);

    if (draw->primitives == (VALUE)0)
    {
        draw->primitives = rb_str_dup(primitive);
    }
    else
    {
        draw->primitives = rb_str_concat(draw->primitives, rb_str_new2("\n"));
        draw->primitives = rb_str_concat(draw->primitives, primitive);
    }

    return self;
}

/**
 * Compact the objects.
 *
 * No Ruby usage (internal function)
 *
 * @param drawptr pointer to a MagickDraw struct
 */
static void
Draw_compact(void *drawptr)
{
    MagickDraw *draw = (MagickDraw *)drawptr;

    if (draw->primitives != (VALUE)0)
    {
        draw->primitives = rb_gc_location(draw->primitives);
    }
}

/**
 * Mark referenced objects.
 *
 * No Ruby usage (internal function)
 *
 * @param drawptr pointer to a MagickDraw struct
 */
static void
Draw_mark(void *drawptr)
{
    MagickDraw *draw = (MagickDraw *)drawptr;

    if (draw->primitives != (VALUE)0)
    {
        rb_gc_mark_movable(draw->primitives);
    }
}


/**
 * Free the memory associated with a Draw object.
 *
 * No Ruby usage (internal function)
 *
 * @param drawptr pointer to a MagickDraw struct
 */
static void
Draw_destroy(void *drawptr)
{
    MagickDraw *draw = (MagickDraw *)drawptr;

    if (draw->info)
    {
        DestroyDrawInfo(draw->info);
        draw->info = NULL;
    }

    release_tmpfiles(draw->tmpfile_ary);

    xfree(drawptr);
}

/**
  * Get Draw object size.
  *
  * No Ruby usage (internal function)
  *
  * @param drawptr pointer to the MagickDraw struct
  */
static size_t
Draw_memsize(const void *drawptr)
{
    return sizeof(MagickDraw);
}

/**
 * Allocate & initialize a DrawOptions object.
 *
 * No Ruby usage (internal function)
 *
 * @return a new DrawOptions object
 */
static VALUE
new_DrawOptions(void)
{
    return DrawOptions_initialize(Draw_alloc(Class_DrawOptions));
}


/**
 * Create a DrawOptions object.
 *
 * - The DrawOptions class is the same as the Draw class except it has only
 *   the attribute writer functions
 *
 * @return [Magick::Image::DrawOptions] a new DrawOptions object
 */
VALUE
DrawOptions_alloc(VALUE klass)
{
    MagickDraw *draw_options;
    VALUE draw_options_obj;

    draw_options = ZALLOC(MagickDraw);
    draw_options_obj = TypedData_Wrap_Struct(klass, &rm_draw_data_type, draw_options);

    RB_GC_GUARD(draw_options_obj);

    return draw_options_obj;
}


/**
 * Initialize a DrawOptions object.
 *
 * @return [Magick::Image::DrawOptions] self
 */
VALUE
DrawOptions_initialize(VALUE self)
{
    MagickDraw *draw_options;
    DrawInfo *info;

    rb_check_frozen(self);
    rm_gvl_check_writable(self);
    TypedData_Get_Struct(self, MagickDraw, &rm_draw_data_type, draw_options);
    info = AcquireDrawInfo();
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    replace_draw_info(draw_options, info);

    if (rb_block_given_p())
    {
        rb_yield(self);
    }

    return self;
}


/**
 * Allocate a new Magick::Image::PolaroidOptions object.
 *
 * - Internally a PolaroidOptions object is the same as a Draw object. The
 *   methods are implemented by Draw methods in rmdraw.cpp.
 *
 * @return [Magick::Image::PolaroidOptions] a new PolaroidOptions object
 */
VALUE
PolaroidOptions_alloc(VALUE klass)
{
    VALUE polaroid_obj;
    ImageInfo *image_info;
    MagickDraw *draw;

    image_info = CloneImageInfo(NULL);

    draw = ZALLOC(MagickDraw);

    draw->info = CloneDrawInfo(image_info, (DrawInfo *) NULL);
    (void) DestroyImageInfo(image_info);

    polaroid_obj = TypedData_Wrap_Struct(klass, &rm_draw_data_type, draw);

    RB_GC_GUARD(polaroid_obj);

    return polaroid_obj;
}


/**
 * Initialize a PolaroidOptions object.
 *
 * @yield [opt]
 * @yieldparam opt [Magick::Image::PolaroidOptions] self
 * @return [Magick::Image::PolaroidOptions] self
 */
VALUE
PolaroidOptions_initialize(VALUE self)
{
    MagickDraw *draw;
    ExceptionInfo *exception;

    // Default shadow color
    draw = get_writable_draw(self);

    exception = AcquireExceptionInfo();
    QueryColorCompliance("gray75", AllCompliance, &draw->shadow_color, exception);
    CHECK_EXCEPTION();
    QueryColorCompliance("#dfdfdf", AllCompliance, &draw->info->border_color, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);

    if (rb_block_given_p())
    {
        rb_yield(self);
    }

    return self;
}


/**
 * Allocate a PolaroidOptions instance.
 *
 * No Ruby usage (internal function)
 *
 * @return new PolaroidOptions object
 */
VALUE
rm_polaroid_new(void)
{
    return PolaroidOptions_initialize(PolaroidOptions_alloc(Class_PolaroidOptions));
}


/**
 * Set the shadow color attribute.
 *
 * @param shadow [Magick::Pixel, String] the shadow color
 * @return [Magick::Pixel, String] the given shadow color
 */
VALUE
PolaroidOptions_shadow_color_eq(VALUE self, VALUE shadow)
{
    MagickDraw *draw;
    PixelColor color;

    get_writable_draw(self);
    Color_to_PixelColor(&color, shadow);
    draw = get_writable_draw(self);
    draw->shadow_color = color;
    return shadow;
}


/**
 * Set the border color.
 *
 * @param border [Magick::Pixel, String] the border color
 * @return [Magick::Pixel, String] the given border color
 */
VALUE
PolaroidOptions_border_color_eq(VALUE self, VALUE border)
{
    MagickDraw *draw;
    PixelColor color;

    get_writable_draw(self);
    Color_to_PixelColor(&color, border);
    draw = get_writable_draw(self);
    draw->info->border_color = color;
    return border;
}


/**
 * Create the image that get_type_metrics measures on when no image is given.
 *
 * No Ruby usage (internal function)
 *
 * @return the image
 */
static VALUE
new_dummy_tm_img(void)
{
    Info *info;
    Image *image;

    info = CloneImageInfo(NULL);
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    image = rm_acquire_image(info);
    DestroyImageInfo(info);

    if (!image)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    return rm_image_new(image);
}


/**
 * Set up where get_type_metrics keeps the image it measures on when no image
 * is given.
 *
 * No Ruby usage (internal function)
 */
void
rm_draw_init(void)
{
#if defined(HAVE_RB_RACTOR_LOCAL_STORAGE_VALUE_NEWKEY)
    dummy_img_key = rb_ractor_local_storage_value_newkey();
#else
    rb_gc_register_address(&dummy_img);
    dummy_img = new_dummy_tm_img();
#endif
}


/**
 * Get the image that get_type_metrics measures on when no image is given,
 * creating it once in each Ractor.
 *
 * No Ruby usage (internal function)
 *
 * @return the image
 */
static VALUE
get_dummy_tm_img(void)
{
#if defined(HAVE_RB_RACTOR_LOCAL_STORAGE_VALUE_NEWKEY)
    VALUE dummy_img;

    if (!rb_ractor_local_storage_value_lookup(dummy_img_key, &dummy_img))
    {
        dummy_img = new_dummy_tm_img();
        rb_ractor_local_storage_value_set(dummy_img_key, dummy_img);
    }
#endif

    return dummy_img;
}


// aliases for common use of structure types; GetMultilineTypeMetrics, GetTypeMetrics
typedef GVL_STRUCT_TYPE(GetTypeMetrics) GVL_STRUCT_TYPE(get_type_metrics);

/**
 * Call a get-type-metrics function.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - called by Draw_get_type_metrics and Draw_get_multiline_type_metrics
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param getter which type metrics to get
 * @return the type metrics
 * @see Draw_get_type_metrics
 * @see Draw_get_multiline_type_metrics
 */
static VALUE
get_type_metrics(int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image;
    MagickDraw *draw;
    DrawInfo *info;
    VALUE t;
    VALUE text_arg = Qnil;
    TypeMetric metrics;
    char *text = NULL;
    size_t text_l;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    switch (argc)
    {
        case 1:                   // use default image
            text_arg = argv[0];
            text = rm_str2cstr(&text_arg, &text_l);
            t = get_dummy_tm_img();
            image = rm_check_readable(t);
            break;
        case 2:
            t = rm_cur_image(argv[0]);
            image = rm_check_readable(t);
            text_arg = argv[1];
            text = rm_str2cstr(&text_arg, &text_l);
            image = rm_check_readable(t);
            break;                  // okay
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    if (text_l == 0)
    {
        rb_raise(rb_eArgError, "no text to measure");
    }

    draw = get_draw(self);
    rm_gvl_check_readable(self);
    // Measured as given: see the comment in Draw_annotate().
    info = CloneDrawInfo(NULL, draw->info);
    magick_clone_string(&info->text, text);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL_FP(call, get_type_metrics, fp, image, info, &metrics, exception);
    call.release(exception);
#else
    DECLARE_GVL_CALL_FP(call, get_type_metrics, fp, image, info, &metrics);
#endif
    if (argc == 2)
    {
        call.read(t);
    }
    okay = mark_draw(call, self, draw).release(info).run<MagickBooleanType>();
    DestroyDrawInfo(info);

    if (!okay)
    {
#if defined(IMAGEMAGICK_7)
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
#else
        rm_check_image_exception(image, RetainOnError);
#endif

        // Shouldn't get here...
        rb_raise(rb_eRuntimeError, "Can't measure text. Are the fonts installed? "
                 "Is the FreeType library installed?");
    }
#if defined(IMAGEMAGICK_7)
    DestroyExceptionInfo(exception);
#endif

    RB_GC_GUARD(t);
    RB_GC_GUARD(text_arg);

    return Import_TypeMetric(&metrics);
}
