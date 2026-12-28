/**
 * Montage class methods.
 *
 * Copyright (c) 2002 - 2009 Timothy P. Hunter
 * Copyright (c) 2009 -      Benjamin Thomas and Omer Bar-or
 * Copyright (c) 2009 -      RMagick contributors
 *
 * @file     rmmontage.cpp
 * @author   Tim Hunter
 */

#include "rmagick.h"

static void Montage_destroy(void *obj);
static size_t Montage_memsize(const void *obj);

const rb_data_type_t rm_montage_data_type = {
    "Magick::ImageList::Montage",
    { NULL, Montage_destroy, Montage_memsize, },
    0, 0,
    RUBY_TYPED_FROZEN_SHAREABLE | RM_TYPED_FREE_IMMEDIATELY,
};


/**
 * Delete the texture image of a MontageInfo, and destroy the MontageInfo.
 *
 * No Ruby usage (internal function)
 *
 * @param info the MontageInfo, or NULL
 */
static void
destroy_montage_info(MontageInfo *info)
{
    if (info)
    {
        // If we saved a temporary texture image, delete it now.
        if (info->texture != NULL)
        {
            rm_delete_temp_image(info->texture);
            magick_free(info->texture);
            info->texture = NULL;
        }
        DestroyMontageInfo(info);
    }
}


/**
 * Destroy the MontageInfo struct and free the MagickMontage struct.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - If the Magick::ImageList::Montage#texture method wrote a texture file, the file is
 *     deleted here.
 *
 * @param obj the montage object
 */
static void
Montage_destroy(void *obj)
{
    MagickMontage *montage = (MagickMontage *)obj;

    destroy_montage_info(montage->info);
    montage->info = NULL;
    xfree(montage);
}


/**
  * Get Montage object size.
  *
  * No Ruby usage (internal function)
  *
  * @param ptr pointer to the MagickMontage struct
  */
static size_t
Montage_memsize(const void *ptr)
{
    return sizeof(MagickMontage);
}


/**
 * Create a new Montage object.
 *
 * @return [Magick::ImageList::Montage] a new Montage object
 */
VALUE
Montage_alloc(VALUE klass)
{
    MontageInfo *montage_info;
    MagickMontage *montage;
    Info *image_info;
    VALUE montage_obj;

    // DO NOT call rm_info_new - we don't want to support an Info parm block.
    image_info = CloneImageInfo(NULL);
    if (!image_info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to initialize Info object");
    }

    montage_info = CloneMontageInfo(image_info, NULL);
    (void) DestroyImageInfo(image_info);

    if (!montage_info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to initialize Magick::ImageList::Montage object");
    }

    montage = ZALLOC(MagickMontage);
    montage->info = montage_info;
    montage->compose = OverCompositeOp;
    montage_obj = TypedData_Wrap_Struct(klass, &rm_montage_data_type, montage);

    RB_GC_GUARD(montage_obj);

    return montage_obj;
}


/**
 * Return the MagickMontage struct of an object that is about to be changed.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Montage object
 * @return the MagickMontage struct
 * @throw FrozenError if the Montage object is frozen
 * @throw RuntimeError if a call in flight is using the Montage object
 */
static MagickMontage *
get_writable_montage(VALUE self)
{
    MagickMontage *montage;

    // A Montage cannot be frozen through #freeze, but check anyway in case it
    // was frozen another way.
    rb_check_frozen(self);
    TypedData_Get_Struct(self, MagickMontage, &rm_montage_data_type, montage);
    rm_gvl_check_writable(self);
    return montage;
}


/**
 * Set background_color value.
 *
 * @param color [Magick::Pixel, String] the color name
 * @return [Magick::Pixel, String] the given color name
 */
VALUE
Montage_background_color_eq(VALUE self, VALUE color)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    Color_to_PixelColor(&montage->info->background_color, color);
    return color;
}


/**
 * Set border_color value.
 *
 * @param color [Magick::Pixel, String] the color name
 * @return [Magick::Pixel, String] the given color name
 */
VALUE
Montage_border_color_eq(VALUE self, VALUE color)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    Color_to_PixelColor(&montage->info->border_color, color);
    return color;
}


/**
 * Set border_width value.
 *
 * @param width [Numeric] the width
 * @return [Numeric] the given width
 */
VALUE
Montage_border_width_eq(VALUE self, VALUE width)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    montage->info->border_width = NUM2ULONG(width);
    return width;
}


/**
 * Set a composition operator.
 *
 * @param compose [Magick::CompositeOperator] the composition operator
 * @return [Magick::CompositeOperator] the given compose operator
 */
VALUE
Montage_compose_eq(VALUE self, VALUE compose)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    VALUE_TO_ENUM(compose, montage->compose, CompositeOperator);
    return compose;
}


/**
 * Set filename value.
 *
 * @param filename [String] the filename
 * @return [String] filename
 */
VALUE
Montage_filename_eq(VALUE self, VALUE filename)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    strlcpy(montage->info->filename, StringValueCStr(filename), sizeof(montage->info->filename));
    return filename;
}


/**
 * Set fill value.
 *
 * @param color [Magick::Pixel, String] the color name
 * @return [Magick::Pixel, String] the given color name
 */
VALUE
Montage_fill_eq(VALUE self, VALUE color)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    Color_to_PixelColor(&montage->info->fill, color);
    return color;
}


/**
 * Set font value.
 *
 * @param font [String] the font name
 * @return [String] the given font name
 */
VALUE
Montage_font_eq(VALUE self, VALUE font)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    magick_clone_string(&montage->info->font, StringValueCStr(font));

    return font;
}


/**
 * Set frame value.
 *
 * - The geometry is a string in the form:
 *      <width>x<height>+<outer-bevel-width>+<inner-bevel-width>
 *   or a Geometry object
 *
 * @param frame_arg [Magick::Geometry, String] the frame geometry
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Montage_frame_eq(VALUE self, VALUE frame_arg)
{
    MagickMontage *montage;
    VALUE frame;

    montage = get_writable_montage(self);
    frame = rb_String(frame_arg);
    magick_clone_string(&montage->info->frame, StringValueCStr(frame));

    RB_GC_GUARD(frame);

    return frame_arg;
}


/**
 * Set geometry value.
 *
 * - The geometry is a string in the form:
 *      <tile-width>x<tile-height>+<distance-between-columns>+<distance-between-rows>
 *   or a Geometry object
 *
 * @param geometry_arg [Magick::Geometry, String] the geometry
 * @return [Magick::Geometry, String] the given geometry
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Montage_geometry_eq(VALUE self, VALUE geometry_arg)
{
    MagickMontage *montage;
    VALUE geometry;

    montage = get_writable_montage(self);
    geometry = rb_String(geometry_arg);
    magick_clone_string(&montage->info->geometry, StringValueCStr(geometry));

    RB_GC_GUARD(geometry);

    return geometry_arg;
}


/**
 * Set gravity value.
 *
 * @param gravity [Magick::GravityType] the gravity type
 * @return [Magick::GravityType] the given gravity
 */
VALUE
Montage_gravity_eq(VALUE self, VALUE gravity)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    VALUE_TO_ENUM(gravity, montage->info->gravity, GravityType);
    return gravity;
}


/**
 * Initialize a Montage object. Does nothing currently.
 *
 * @return [Magick::ImageList::Montage] self
 */
VALUE
Montage_initialize(VALUE self)
{
    // Nothing to do!
    return self;
}


/**
 * Initialize clone, dup methods.
 *
 * @param orig the original object
 * @return [Magick::ImageList::Montage] self
 */
VALUE
Montage_init_copy(VALUE self, VALUE orig)
{
    MagickMontage *copy, *original;
    MontageInfo *info;
    char texture[MaxTextExtent];
    bool has_texture = false;

    if (!rm_check_init_copy(self, orig))
    {
        return self;
    }
    rm_gvl_check_writable(self);
    rm_gvl_check_readable(orig);
    TypedData_Get_Struct(orig, MagickMontage, &rm_montage_data_type, original);
    TypedData_Get_Struct(self, MagickMontage, &rm_montage_data_type, copy);

    // The texture names a temporary image that the copy must own by itself.
    if (original->info->texture)
    {
        has_texture = rm_copy_temp_image(original->info->texture, texture, sizeof(texture));
    }

    // Copy in place what CloneMontageInfo copies, since it leaks its default geometry.
    info = copy->info;
    magick_clone_string(&info->geometry, original->info->geometry);
    magick_clone_string(&info->tile, original->info->tile);
    magick_clone_string(&info->title, original->info->title);
    magick_clone_string(&info->frame, original->info->frame);
    magick_clone_string(&info->font, original->info->font);
    if (info->texture)
    {
        rm_delete_temp_image(info->texture);
    }
    magick_clone_string(&info->texture, has_texture ? texture : NULL);
    info->pointsize = original->info->pointsize;
    info->border_width = original->info->border_width;
    info->shadow = original->info->shadow;
    info->fill = original->info->fill;
    info->stroke = original->info->stroke;
    info->background_color = original->info->background_color;
    info->border_color = original->info->border_color;
    info->matte_color = original->info->matte_color;
    info->gravity = original->info->gravity;
    CopyMagickString(info->filename, original->info->filename, sizeof(info->filename));
    info->debug = IsEventLogging();
    copy->compose = original->compose;

    return self;
}


/**
 * Set matte_color value.
 *
 * @param color [Magick::Pixel, String] the color name
 * @return [Magick::Pixel, String] the given color name
 */
VALUE
Montage_matte_color_eq(VALUE self, VALUE color)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    Color_to_PixelColor(&montage->info->matte_color, color);
    return color;
}


/**
 * Set pointsize value.
 *
 * @param size [Numeric] the point size
 * @return [Numeric] the given point size
 */
VALUE
Montage_pointsize_eq(VALUE self, VALUE size)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    montage->info->pointsize = NUM2DBL(size);
    return size;
}


/**
 * Set shadow value.
 *
 * @param shadow [Bool] true if the shadow will be enabled
 * @return [Bool] the given value
 */
VALUE
Montage_shadow_eq(VALUE self, VALUE shadow)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    montage->info->shadow = (MagickBooleanType) RTEST(shadow);
    return shadow;
}


/**
 * Set stroke value.
 *
 * @param color [Magick::Pixel, String] the color name
 * @return [Magick::Pixel, String] the given color name
 */
VALUE
Montage_stroke_eq(VALUE self, VALUE color)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    Color_to_PixelColor(&montage->info->stroke, color);
    return color;
}


/**
 * Set texture value.
 *
 * @param texture [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *   imagelist, uses the current image.
 * @return [Magick::Image] the given texture image
 */
VALUE
Montage_texture_eq(VALUE self, VALUE texture)
{
    MagickMontage *montage;
    Image *texture_image;
    char temp_name[MaxTextExtent];

    montage = get_writable_montage(self);
    texture = rm_cur_image(texture);
    texture_image = rm_check_readable(texture);

    // If we had a previously defined temp texture image,
    // remove it now in preparation for this new one.
    if (montage->info->texture)
    {
        rm_delete_temp_image(montage->info->texture);
        magick_free(montage->info->texture);
        montage->info->texture = NULL;
    }

    // Write a temp copy of the image & save its name.
    rm_write_temp_image(texture_image, temp_name, sizeof(temp_name));
    magick_clone_string(&montage->info->texture, temp_name);

    return texture;
}


/**
 * Check the size of a tile geometry and the number of tiles in it.
 *
 * No Ruby usage (internal function)
 *
 * @param tile the tile geometry
 * @throw ArgumentError if the string is too long or there are too many tiles
 */
static void
check_tile(const char *tile)
{
    // MontageImages() divides by columns * rows, which can overflow to 0, and loops that many times
    // without a way to interrupt it. It also parses the string again for each row.
    static const size_t MAX_TILES = 1000000;
    static const size_t MAX_TILE_SIZE = 100;
    size_t size = strlen(tile);
    size_t columns = 0, rows = 0;
    ssize_t x, y;

    if (size > MAX_TILE_SIZE)
    {
        rb_raise(rb_eArgError, "tile must not be longer than %" RMIuSIZE " bytes (%" RMIuSIZE " bytes given)",
                 MAX_TILE_SIZE, size);
    }

    GetGeometry(tile, &x, &y, &columns, &rows);
    // A missing value is 0. MontageImages() computes it from the number of images.
    columns = max(columns, (size_t)1);
    rows = max(rows, (size_t)1);

    if (columns > MAX_TILES / rows)
    {
        rb_raise(rb_eArgError, "tile must not have more than %" RMIuSIZE " tiles (%s given)", MAX_TILES, tile);
    }
}


/**
 * Set tile value.
 *
 * - The tile is a string in the form:
 *      <columns>x<rows>
 *   or a Geometry object
 * - The number of columns multiplied by the number of rows must not be more than 1000000, and the
 *   string must not be longer than 100 bytes.
 *
 * @param tile_arg [Magick::Geometry, String] the tile geometry
 * @return [Magick::Geometry, String] the given tile geometry
 * @raise [ArgumentError] if there are more than 1000000 tiles or the string is longer than 100 bytes
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Montage_tile_eq(VALUE self, VALUE tile_arg)
{
    MagickMontage *montage;
    VALUE tile;

    montage = get_writable_montage(self);
    tile = rb_String(tile_arg);
    const char *tile_str = StringValueCStr(tile);
    check_tile(tile_str);
    magick_clone_string(&montage->info->tile, tile_str);

    RB_GC_GUARD(tile);

    return tile_arg;
}


/**
 * Set title value. The title is drawn as it is: a %[...] or %x escape in it is not replaced.
 *
 * @param title [String] the title
 * @return [String] the given title
 */
VALUE
Montage_title_eq(VALUE self, VALUE title)
{
    MagickMontage *montage;

    montage = get_writable_montage(self);
    VALUE escaped = rm_escape_property_text(StringValueCStr(title));
    magick_clone_string(&montage->info->title, RSTRING_PTR(escaped));
    RB_GC_GUARD(escaped);
    return title;
}


/**
 * Return a new Magick::ImageList::Montage object.
 *
 * No Ruby usage (internal function)
 *
 * @return a new Magick::ImageList::Montage object
 */
VALUE
rm_montage_new(void)
{
    return Montage_initialize(Montage_alloc(Class_Montage));
}
