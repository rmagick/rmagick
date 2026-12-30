/**
 * ImageList class methods.
 *
 * Copyright (c) 2002 - 2009 Timothy P. Hunter
 * Copyright (c) 2009 -      Benjamin Thomas and Omer Bar-or
 * Copyright (c) 2009 -      RMagick contributors
 *
 * @file     rmilist.cpp
 * @author   Tim Hunter
 */

#include "rmagick.h"

enum LinkMode
{
    LinkRead,
    LinkCopy,
    LinkChange,
    LinkWrite
};

struct ImagesFromImageList_Args
{
    VALUE imagelist;
    VALUE *linked;
    Image *images;
    LinkMode mode;
    VALUE held;
};

struct LinkedImages_Args
{
    Image *images;
    Image *image;
    Info *info;
    VALUE image_ary;
};

static void sync_linked_image_options(Image *, Image *, Info *, VALUE, ExceptionInfo *);
static Image *images_from_imagelist(VALUE, VALUE *, LinkMode mode = LinkRead, VALUE held = Qnil);
static void check_images(VALUE, Image *(*)(VALUE));
static VALUE images_from_imagelist_protected(VALUE);
static VALUE imagelist_images(VALUE);
static long imagelist_length(VALUE);
static long check_imagelist_length(VALUE);
static void imagelist_push(VALUE, VALUE);
static VALUE ImageList_new(void);


DEFINE_GVL_STUB3(AppendImages, const Image *, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB2(CoalesceImages, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(DisposeImages, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(EvaluateImages, const Image *, const MagickEvaluateOperator, ExceptionInfo *);
DEFINE_GVL_STUB4(ImagesToBlob, const ImageInfo *, Image *, size_t *, ExceptionInfo *);
DEFINE_GVL_STUB3(MergeImageLayers, Image *, const LayerMethod, ExceptionInfo *);
DEFINE_GVL_STUB3(MontageImages, const Image *, const MontageInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(MorphImages, const Image *, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB2(OptimizeImageLayers, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(OptimizePlusImageLayers, const Image *, ExceptionInfo *);
#if defined(IMAGEMAGICK_7)
DEFINE_GVL_STUB3(AnimateImages, const ImageInfo *, Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(CombineImages, const Image *, const ColorspaceType, ExceptionInfo *);
DEFINE_GVL_STUB3(CompareImagesLayers, const Image *, const LayerMethod, ExceptionInfo *);
DEFINE_GVL_STUB3(QuantizeImages, const QuantizeInfo *, Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(RemapImages, const QuantizeInfo *, Image *, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(WriteImage, const ImageInfo *, Image *, ExceptionInfo *);
#else
DEFINE_GVL_STUB2(AnimateImages, const ImageInfo *, Image *);
DEFINE_GVL_STUB3(CombineImages, const Image *, const ChannelType, ExceptionInfo *);
DEFINE_GVL_STUB3(CompareImageLayers, const Image *, const ImageLayerMethod, ExceptionInfo *);
DEFINE_GVL_STUB2(DeconstructImages, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(QuantizeImages, const QuantizeInfo *, Image *);
DEFINE_GVL_STUB3(RemapImages, const QuantizeInfo *, Image *, const Image *);
DEFINE_GVL_STUB2(WriteImage, const ImageInfo *, Image *);
#endif

DEFINE_GVL_VOID_STUB6(CompositeLayers, Image *, const CompositeOperator, Image *, const ssize_t, const ssize_t, ExceptionInfo *);
DEFINE_GVL_VOID_STUB2(OptimizeImageTransparency, const Image *, ExceptionInfo *);
DEFINE_GVL_VOID_STUB2(RemoveDuplicateLayers, Image **, ExceptionInfo *);
DEFINE_GVL_VOID_STUB2(RemoveZeroDelayLayers, Image **, ExceptionInfo *);


// Destroy the image list that *ptr points to when the cleanup runs, since the
// call may replace the first image of the list.
static void
destroy_list_at(void *ptr, intptr_t arg ATTRIBUTE_UNUSED)
{
    DestroyImageList(*(Image **)ptr);
}


/**
 * Repeatedly display the images in the images array to an XWindow screen. The
 * +delay+ argument is the number of 1/100ths of a second (0 to 65535) to delay
 * between images.
 *
 * @overload animate
 *
 * @overload animate(delay)
 *   @param delay [Numeric] the length of time between each image in an animation
 *   @yield [info]
 *   @yieldparam info [Magick::Image::Info]
 *
 * @return [Magick::ImageList] self
 */

VALUE
ImageList_animate(int argc, VALUE *argv, VALUE self)
{
    Image *images;
    Info *info;
    VALUE info_obj;
    unsigned int delay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    if (argc == 1)
    {
        delay = NUM2UINT(argv[0]);
    }
    if (argc > 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
    }

    // Create a new Info object to use with this call
    info_obj = rm_info_new();

    // Convert the images array to an images sequence.
    VALUE linked;
    if (argc == 1)
    {
        check_images(self, rm_check_writable);
    }
    images = images_from_imagelist(self, &linked, LinkChange);

    if (argc == 1)
    {
        Image *img;

        for (img = images; img; img = GetNextImageInList(img))
        {
            img->delay = delay;
        }
    }

    info = rm_info_get(info_obj);
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, AnimateImages, info, images, exception);
    call.update_each(linked).read(info_obj).split(images).release(exception).run<void>();
    rm_split(images);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, AnimateImages, info, images);
    call.update_each(linked).read(info_obj).split(images).run<void>();
    rm_split(images);
    rm_check_image_exception(images, RetainOnError);
#endif

    RB_GC_GUARD(linked);
    RB_GC_GUARD(info_obj);

    return self;
}


/**
 * Append all the images
 *
 * @param stack_arg [Boolean] true to stack the images top-to-bottom, false to place them left-to-right
 * @return [Magick::Image] a frame object for the result
 */
VALUE
ImageList_append(VALUE self, VALUE stack_arg)
{
    Image *images, *new_image;
    MagickBooleanType stack;
    ExceptionInfo *exception;

    // Convert the image array to an image sequence.
    VALUE linked;
    images = images_from_imagelist(self, &linked);

    // If stack == true, stack rectangular images top-to-bottom,
    // otherwise left-to-right.
    stack = (MagickBooleanType)RTEST(stack_arg);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, AppendImages, images, stack, exception);
    new_image = call.read_each(linked).split(images).release(exception).run<Image *>();
    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


#if !defined(IMAGEMAGICK_7)
enum BlackState
{
    BlackUnreadable,
    BlackMissing,
    BlackPresent
};

/**
 * Check whether an image has a black channel. A pinged image can have no readable pixels at all.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return the state of the black channel
 */
static BlackState
black_state(const Image *image)
{
    ExceptionInfo *exception = AcquireExceptionInfo();
    CacheView *view = AcquireVirtualCacheView(image, exception);
    BlackState black = BlackUnreadable;

    if (GetCacheViewVirtualPixels(view, 0, 0, 1, 1, exception))
    {
        black = GetCacheViewVirtualIndexQueue(view) ? BlackPresent : BlackMissing;
    }
    DestroyCacheView(view);
    DestroyExceptionInfo(exception);

    return black;
}


/**
 * Check whether EvaluateImages can average the images. It clones the image with the most channels for
 * the result. If that is a CMYK image, it reads the black channel of every image.
 *
 * No Ruby usage (internal function)
 *
 * @param images the images
 * @return false if EvaluateImages would read a black channel that does not exist
 */
static bool
can_average(const Image *images)
{
    const Image *canvas = images;
    int most_channels = 0;

    for (const Image *image = images; image; image = GetNextImageInList(image))
    {
        int channels = 3 + (image->matte ? 1 : 0) + (image->colorspace == CMYKColorspace ? 1 : 0);
        if (channels > most_channels)
        {
            most_channels = channels;
            canvas = image;
        }
    }

    if (canvas->colorspace != CMYKColorspace)
    {
        return true;
    }

    for (const Image *image = images; image; image = GetNextImageInList(image))
    {
        switch (black_state(image))
        {
        case BlackUnreadable:
            // EvaluateImages does not read the images after this one.
            return true;
        case BlackMissing:
            return false;
        case BlackPresent:
            break;
        }
    }

    return true;
}
#endif


/**
 * Average all images together
 *
 * @return [Magick::Image] a frame object for the averaged image
 * @raise [ArgumentError] on ImageMagick 6, if the result is a CMYK image and one of the images has no
 *   black channel
 */
VALUE
ImageList_average(VALUE self)
{
    Image *images, *new_image;
    ExceptionInfo *exception;

    // Convert the images array to an images sequence.
    VALUE linked;
    images = images_from_imagelist(self, &linked);

#if !defined(IMAGEMAGICK_7)
    if (!can_average(images))
    {
        rm_split(images);
        RB_GC_GUARD(linked);
        rb_raise(rb_eArgError, "the images must have the same colorspace to average CMYK images");
    }
#endif

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, EvaluateImages, images, MeanEvaluateOperator, exception);
    new_image = call.read_each(linked).split(images).release(exception).run<Image *>();
    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Composites a set of images while respecting any page offsets and disposal methods.
 *
 * - Respects the delay, matte, and start_loop fields in each image.
 *
 * @return [Magick::ImageList] a new image with the coalesced image sequence return stored in the
 *   images array
 */
VALUE
ImageList_coalesce(VALUE self)
{
    Image *images, *new_images;
    ExceptionInfo *exception;

    // Convert the image array to an image sequence.
    VALUE linked;
    images = images_from_imagelist(self, &linked);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, CoalesceImages, images, exception);
    new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_imagelist_from_images(new_images);
}


/**
 * Combines the images using the specified colorspace.
 *
 * @overload combine
 *
 * @overload combine(colorspace)
 *   @param colorspace [Magick::ColorspaceType] the colorspace
 *
 * @return [Magick::Image] a new image
 */
VALUE ImageList_combine(int argc, VALUE *argv, VALUE self)
{
#if defined(IMAGEMAGICK_6)
    ChannelType channel;
    Image *head;
#endif
    ColorspaceType colorspace;
    long len;
    Image *images, *new_image;
    ExceptionInfo *exception;

    len = check_imagelist_length(self);

    switch (argc)
    {
        case 1:
            VALUE_TO_ENUM(argv[0], colorspace, ColorspaceType);
            break;
        case 0:
            colorspace = sRGBColorspace;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (expected 1, got %d)", argc);
            break;
    }

#if defined(IMAGEMAGICK_7)
    if (len > 5)
    {
        rb_raise(rb_eArgError, "invalid number of images in this image list");
    }
    if (len == 5 && colorspace != CMYKColorspace)
    {
        rb_raise(rb_eArgError, "invalid number of images in this image list");
    }
#else
    channel = RedChannel;
    switch (len)
    {
        case 5:
            if (colorspace == CMYKColorspace)
                channel = (ChannelType)(channel | AlphaChannel);
            else
                rb_raise(rb_eArgError, "invalid number of images in this image list");
        case 4:
            if (colorspace == CMYKColorspace)
                channel = (ChannelType)(channel | IndexChannel);
            else
                channel = (ChannelType)(channel | AlphaChannel);
        case 3:
            channel = (ChannelType)(channel | GreenChannel);
            channel = (ChannelType)(channel | BlueChannel);
            break;
        case 2:
            channel = (ChannelType)(channel | AlphaChannel);
            break;
        case 1:
            break;
        default:
            rb_raise(rb_eArgError, "invalid number of images in this image list");
            break;
    }
#endif

    VALUE linked;
    images = images_from_imagelist(self, &linked);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_6)
    head = CloneImage(images, 0, 0, MagickTrue, exception);
    if (!head)
    {
        rm_split(images);
        rm_check_exception(exception, NULL, DestroyOnError);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    SetImageColorspace(head, colorspace);
    head->next = images->next;
    if (head->next)
    {
        head->next->previous = head;
    }
    images->next = NULL;
    images = head;
    DECLARE_GVL_CALL(call, CombineImages, images, channel, exception);
    call.read_each(linked).split(images).destroy(head);
#else
    DECLARE_GVL_CALL(call, CombineImages, images, colorspace, exception);
    call.read_each(linked).split(images);
#endif
    new_image = call.release(exception).run<Image *>();

    rm_split(images);
    RB_GC_GUARD(linked);
#if defined(IMAGEMAGICK_6)
    DestroyImage(head);
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * An image from source images is composited over an image from receiver's list until one list is finished.
 *
 * @overload composite_layers(images)
 *   @param images [Magick::ImageList] the source images
 *
 * @overload composite_layers(images, composite_op)
 *   - Default operator is {Magick::OverCompositeOp}
 *   @param images [Magick::ImageList] the source images
 *   @param composite_op [Magick::CompositeOperator] the operator
 *
 * @return [Magick::ImageList] a new imagelist
 */
VALUE
ImageList_composite_layers(int argc, VALUE *argv, VALUE self)
{
    VALUE source_images;
    Image *source, *new_images;
    RectangleInfo geometry;
    CompositeOperator composite_op = OverCompositeOp;
    ExceptionInfo *exception;

    switch (argc)
    {
        case 2:
            VALUE_TO_ENUM(argv[1], composite_op, CompositeOperator);
        case 1:
            source_images = argv[0];
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (expected 1 or 2, got %d)", argc);
            break;
    }

    // Convert ImageLists to image sequences.
    VALUE linked, source_linked = Qnil;
    new_images = images_from_imagelist(self, &linked, LinkCopy);

    // new_images is not owned by any Ruby object yet, so resolving the source
    // list has to be able to unwind without abandoning it.
    struct ImagesFromImageList_Args source_args = { source_images, &source_linked, NULL, LinkRead, linked };
    int state = 0;
    rb_protect(images_from_imagelist_protected, (VALUE)&source_args, &state);
    if (state)
    {
        DestroyImageList(new_images);
        rb_jump_tag(state);
    }
    source = source_args.images;

    SetGeometry(new_images, &geometry);
    ParseAbsoluteGeometry(new_images->geometry, &geometry);

    geometry.width  = source->page.width != 0 ? source->page.width : source->columns;
    geometry.height = source->page.height != 0 ? source->page.height : source->rows;
    GravityAdjustGeometry(new_images->page.width  != 0 ? new_images->page.width  : new_images->columns,
                          new_images->page.height != 0 ? new_images->page.height : new_images->rows,
                          new_images->gravity, &geometry);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, CompositeLayers, new_images, composite_op, source, geometry.x, geometry.y, exception);
    call.read_each(source_linked).read_each(linked).split(source).destroy(new_images).release(exception).run<void>();
    rm_split(source);
    RB_GC_GUARD(source_linked);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(source_images);

    return rm_imagelist_from_images(new_images);
}


/**
 * Compare each image with the next in a sequence and returns the maximum
 * bounding region of any pixel differences it discovers.
 *
 * @return [Magick::ImageList] a new imagelist
 */
VALUE
ImageList_deconstruct(VALUE self)
{
    Image *new_images, *images;
    ExceptionInfo *exception;

    VALUE linked;
    images = images_from_imagelist(self, &linked);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, CompareImagesLayers, images, CompareAnyLayer, exception);
    new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
#else
    DECLARE_GVL_CALL(call, DeconstructImages, images, exception);
    new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
#endif
    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_imagelist_from_images(new_images);
}


/**
 * Display all the images to an X window screen.
 *
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [Magick::ImageList] self
 */
VALUE
ImageList_display(VALUE self)
{
    Image *images;
    Info *info;
    VALUE info_obj;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    // Create a new Info object to use with this call
    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    // Convert the images array to an images sequence.
    VALUE linked;
    images = images_from_imagelist(self, &linked);
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DisplayImages(info, images, exception);
    rm_split(images);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DisplayImages(info, images);
    rm_split(images);
    rm_check_image_exception(images, RetainOnError);
#endif

    RB_GC_GUARD(linked);
    RB_GC_GUARD(info_obj);

    return self;
}


/**
 * Merge all the images into a single image.
 *
 * @return [Magick::Image] the new image
 */
VALUE
ImageList_flatten_images(VALUE self)
{
    Image *images, *new_image;
    ExceptionInfo *exception;

    VALUE linked;
    images = images_from_imagelist(self, &linked);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, MergeImageLayers, images, FlattenLayer, exception);
    new_image = call.read_each(linked).split(images).release(exception).run<Image *>();

    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Check the label that ImageList#montage draws under an image.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the Image object
 * @return the C image structure for the image
 * @throw ArgumentError if the label is too long or has too many lines
 */
static Image *
check_montage_label(VALUE obj)
{
    // The label with the most lines sets the height of all the rows of tiles.
    static const size_t MAX_LINES = 100;
    Image *image = rm_check_readable(obj);
    size_t lines = MultilineCensus(rm_check_property_size(image, "Label"));

    if (lines > MAX_LINES)
    {
        rb_raise(rb_eArgError, "the Label property must not have more than %" RMIuSIZE " lines (%" RMIuSIZE " lines given)",
                 MAX_LINES, lines);
    }

    return image;
}


/**
 * Tile one or more thumbnails across an image canvas. If an image has a "Label" property, the
 * value is drawn under its tile. The label must not be longer than 1000 bytes or have more than
 * 100 lines.
 *
 * @overload montage
 *
 * @overload montage
 *   Creates {Magick::ImageList::Montage} object, yields it to block
 *   if present.
 *   @yield [opt]
 *   @yieldparam opt [Magick::ImageList::Montage]
 *
 * @return [Magick::ImageList] a new image list
 * @raise [ArgumentError] if a label is longer than 1000 bytes or has more than 100 lines
 */
VALUE
ImageList_montage(VALUE self)
{
    VALUE montage_obj;
    MagickMontage *montage;
    Image *new_images, *images;
    ExceptionInfo *exception;

    // Create a new instance of the Magick::ImageList::Montage class
    montage_obj = rm_montage_new();
    if (rb_block_given_p())
    {
        rb_yield(montage_obj);
    }

    TypedData_Get_Struct(montage_obj, MagickMontage, &rm_montage_data_type, montage);

    check_images(self, check_montage_label);

    VALUE linked;
    // The list links copies of the images, so the options below leave the
    // images of the imagelist as they are.
    images = images_from_imagelist(self, &linked, LinkRead, montage_obj);

    for (Image *image = images; image; image = GetNextImageInList(image))
    {
        if (montage->compose != UndefinedCompositeOp)
        {
            image->compose = montage->compose;
        }
        image->background_color = montage->info->background_color;
        image->border_color = montage->info->border_color;
        image->matte_color = montage->info->matte_color;
        image->gravity = montage->info->gravity;
    }

    exception = AcquireExceptionInfo();

    // MontageImage can return more than one image.
    DECLARE_GVL_CALL(call, MontageImages, images, montage->info, exception);
    new_images = call.read_each(linked).read(montage_obj).split(images).release(exception).run<Image *>();
    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(montage_obj);

    return rm_imagelist_from_images(new_images);
}


/**
 * The first image is transformed into the second by a number of intervening
 * images as specified by "nimages". With only one image, returns "nimages"
 * copies of it.
 *
 * @note Sets +@scenes+ to 0
 * @param nimages [Numeric] the number of images
 * @return [Magick::ImageList] a new image list with the images array set to the morph sequence.
 */
VALUE
ImageList_morph(VALUE self, VALUE nimages)
{
    Image *images, *new_images;
    ExceptionInfo *exception;
    size_t number_images;


    // Use a signed long so we can test for a negative argument.
    if (NUM2LONG(nimages) <= 0)
    {
        rb_raise(rb_eArgError, "number of intervening images must be > 0");
    }

    number_images = NUM2LONG(nimages);
    VALUE linked;
    images = images_from_imagelist(self, &linked);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, MorphImages, images, number_images, exception);
    new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_imagelist_from_images(new_images);
}


/**
 * Merge all the images into a single image.
 *
 * @return [Magick::Image] the new image
 */
VALUE
ImageList_mosaic(VALUE self)
{
    Image *images, *new_image;
    ExceptionInfo *exception;

    VALUE linked;
    images = images_from_imagelist(self, &linked);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, MergeImageLayers, images, MosaicLayer, exception);
    new_image = call.read_each(linked).split(images).release(exception).run<Image *>();

    rm_split(images);
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Optimizes or compares the images in the list.
 * Equivalent to the -layers option in ImageMagick's mogrify command.
 *
 * @param method [Magick::LayerMethod] the method to use
 * @return [Magick::ImageList] a new imagelist
 */
VALUE
ImageList_optimize_layers(VALUE self, VALUE method)
{
    Image *images, *new_images, *new_images2;
    LayerMethod mthd;
    ExceptionInfo *exception;
    QuantizeInfo quantize_info;
    bool copies;

    new_images2 = NULL;     // defeat "unused variable" message

    VALUE_TO_ENUM(method, mthd, LayerMethod);
    // These methods change the images in place, so they take the copies.
    copies = mthd == OptimizeTransLayer || mthd == RemoveDupsLayer || mthd == RemoveZeroLayer || mthd == TrimBoundsLayer;
    VALUE linked;
    images = images_from_imagelist(self, &linked, copies ? LinkCopy : LinkRead);

    exception = AcquireExceptionInfo();
    switch (mthd)
    {
        case CoalesceLayer:
            {
                DECLARE_GVL_CALL(call, CoalesceImages, images, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
        case DisposeLayer:
            {
                DECLARE_GVL_CALL(call, DisposeImages, images, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
        case OptimizeTransLayer:
            {
                new_images = images;
                DECLARE_GVL_CALL(call, OptimizeImageTransparency, new_images, exception);
                call.read_each(linked).destroy(new_images).release(exception).run<void>();
            }
            break;
        case RemoveDupsLayer:
            {
                new_images = images;
                DECLARE_GVL_CALL(call, RemoveDuplicateLayers, &new_images, exception);
                call.read_each(linked).cleanup(destroy_list_at, &new_images).release(exception).run<void>();
            }
            break;
        case RemoveZeroLayer:
            {
                new_images = images;
                DECLARE_GVL_CALL(call, RemoveZeroDelayLayers, &new_images, exception);
                call.read_each(linked).cleanup(destroy_list_at, &new_images).release(exception).run<void>();
            }
            break;
        case CompositeLayer:
            rm_split(images);
            DestroyExceptionInfo(exception);
            rb_raise(rb_eNotImpError, "Magick::CompositeLayer is not supported. Use the composite_layers method instead.");
            break;
            // In 6.3.4-ish, OptimizeImageLayer replaced OptimizeLayer
        case OptimizeImageLayer:
            {
                DECLARE_GVL_CALL(call, OptimizeImageLayers, images, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
            // and OptimizeLayer became a "General Purpose, GIF Animation Optimizer" (ref. mogrify.c)
        case OptimizeLayer:
            {
                DECLARE_GVL_CALL(coalesce_call, CoalesceImages, images, exception);
                new_images = coalesce_call.read_each(linked).split(images).release(exception).run<Image *>();
                rm_split(images);
                rm_check_exception(exception, new_images, DestroyOnError);

                DECLARE_GVL_CALL(optimize_call, OptimizeImageLayers, new_images, exception);
                new_images2 = optimize_call.destroy(new_images).release(exception).run<Image *>();
                DestroyImageList(new_images);
                rm_check_exception(exception, new_images2, DestroyOnError);

                new_images = new_images2;
                DECLARE_GVL_CALL(transparency_call, OptimizeImageTransparency, new_images, exception);
                transparency_call.destroy(new_images).release(exception).run<void>();
                rm_check_exception(exception, new_images, DestroyOnError);
                // mogrify supports -dither here. We don't.
                GetQuantizeInfo(&quantize_info);
#if defined(IMAGEMAGICK_7)
                DECLARE_GVL_CALL(remap_call, RemapImages, &quantize_info, new_images, NULL, exception);
#else
                DECLARE_GVL_CALL(remap_call, RemapImages, &quantize_info, new_images, NULL);
#endif
                remap_call.destroy(new_images).release(exception).run<void>();

            }
            break;
        case OptimizePlusLayer:
            {
                DECLARE_GVL_CALL(call, OptimizePlusImageLayers, images, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
        case CompareAnyLayer:
        case CompareClearLayer:
        case CompareOverlayLayer:
            {
#if defined(IMAGEMAGICK_7)
                DECLARE_GVL_CALL(call, CompareImagesLayers, images, mthd, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
#else
                DECLARE_GVL_CALL(call, CompareImageLayers, images, mthd, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
#endif
            }
            break;
        case MosaicLayer:
            {
                DECLARE_GVL_CALL(call, MergeImageLayers, images, mthd, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
        case FlattenLayer:
            {
                DECLARE_GVL_CALL(call, MergeImageLayers, images, mthd, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
        case MergeLayer:
            {
                DECLARE_GVL_CALL(call, MergeImageLayers, images, mthd, exception);
                new_images = call.read_each(linked).split(images).release(exception).run<Image *>();
            }
            break;
        case TrimBoundsLayer:
            {
                new_images = images;
                DECLARE_GVL_CALL(call, MergeImageLayers, new_images, mthd, exception);
                call.read_each(linked).destroy(new_images).release(exception).run<void>();
            }
            break;
        default:
            rm_split(images);
            DestroyExceptionInfo(exception);
            rb_raise(rb_eArgError, "undefined layer method");
            break;
    }

    if (!copies)
    {
        rm_split(images);
    }
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_imagelist_from_images(new_images);
}


/**
 * Create a new ImageList object with no images.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - this simply calls ImageList.new() in rmagick_internal.rb
 *
 * @return a new imagelist
 */
static VALUE
ImageList_new(void)
{
    return rb_funcall(Class_ImageList, rm_ID_new, 0);
}


/**
 * Construct a new imagelist object from a list of images.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Sets \@scene to 0.
 *
 * @param images the images
 * @return a new imagelist
 * @see images_from_imagelist
 */
VALUE
rm_imagelist_from_images(Image *images)
{
    VALUE new_imagelist;

    rm_ensure_result(images);

    new_imagelist = ImageList_new();

    while (images)
    {
        Image *image;

        image = RemoveFirstImageFromList(&images);
        imagelist_push(new_imagelist, rm_image_new(image));
    }

    rb_iv_set(new_imagelist, "@scene", INT2FIX(0));

    RB_GC_GUARD(new_imagelist);

    return new_imagelist;
}


/**
 * Run a check that raises on each image in the imagelist.
 *
 * No Ruby usage (internal function)
 *
 * @param imagelist the imagelist
 * @param check rm_check_writable, rm_check_frozen or check_montage_label
 */
static void
check_images(VALUE imagelist, Image *(*check)(VALUE))
{
    VALUE images = imagelist_images(imagelist);

    for (long i = 0; i < RARRAY_LEN(images); i++)
    {
        check(rb_ary_entry(images, i));
    }
}


static bool
link_changes(LinkMode mode)
{
    return mode == LinkChange || mode == LinkWrite;
}


// Check an image of the imagelist as the method uses it
static Image *
check_link(VALUE obj, LinkMode mode)
{
    if (link_changes(mode) && !OBJ_FROZEN(obj))
    {
        return rm_check_writable(obj);
    }
    return rm_check_readable(obj);
}


// Link the images of the imagelist, keeping the head so far in args->images
static VALUE
link_images(VALUE arg)
{
    struct ImagesFromImageList_Args *args = (struct ImagesFromImageList_Args *)arg;
    long x, len;
    VALUE images, t;

    len = check_imagelist_length(args->imagelist);

    images = rb_ary_dup(rb_iv_get(args->imagelist, "@images"));
    for (x = 0; x < len; x++)
    {
        Image *image;

        t = rb_ary_entry(images, x);
        image = check_link(t, args->mode);
        // Avoid a loop in this linked imagelist, issue #202. A frozen image can
        // be shared with another Ractor, which may be linking it into a list of
        // its own. A method that reads the images links copies, since another
        // call may read an image meanwhile and must see it alone.
        if (!link_changes(args->mode) || OBJ_FROZEN(t) || args->images == image || GetPreviousImageInList(image) != NULL || GetNextImageInList(image) != NULL)
        {
            // ImageMagick reads the pixels to write through the default nexus of
            // the pixel cache, so a frozen image to write gets a cache of its own.
            bool changes = link_changes(args->mode);

            image = args->mode == LinkWrite && OBJ_FROZEN(t) ? rm_copy_image(image, images, args->held, changes)
                                                             : rm_clone_image(image, images, args->held, changes);

            // Wrap raw ImageMagick object by Ruby object to destroy using Ruby's GC.
            rb_ary_push(*args->linked, rm_image_wrap(image));
        }
        // *linked keeps the objects whose images are linked, so that the GC
        // cannot reclaim them and the caller can register them. It keeps t
        // too when its image is cloned, as the clone shares its pixel cache.
        rb_ary_push(*args->linked, t);
        AppendImageToList(&args->images, image);
    }

    RB_GC_GUARD(images);
    RB_GC_GUARD(t);

    return Qnil;
}

// Unwrap the copies in the list, for the caller to destroy them
static void
take_copies(Image *images, VALUE linked)
{
    Image *image = images;

    for (long i = 0; image && i < RARRAY_LEN(linked); i++)
    {
        VALUE obj = rb_ary_entry(linked, i);

        if (rm_image_get(obj) == image)
        {
            rm_image_set(obj, NULL);
            image = GetNextImageInList(image);
        }
    }
}


/**
 * Convert an array of Image *s to an ImageMagick scene sequence (i.e. a
 * doubly-linked list of Images).
 *
 * No Ruby usage (internal function)
 *
 * @param imagelist the imagelist
 * @param linked set to an Array of the Image objects whose images the list
 *   uses, for the caller to register
 * @param mode whether the caller reads, changes or writes the images, or
 *   takes copies of them as its own to change. The copies of frozen images to
 *   write get pixel caches of their own.
 * @param held another object that the caller uses, such as an Image or the
 *   Montage options, an Array of them, or nil
 * @return a pointer to the head of the scene sequence list, which the caller
 *   destroys with LinkCopy and splits otherwise
 * @see rm_imagelist_from_images
 */
static Image *
images_from_imagelist(VALUE imagelist, VALUE *linked, LinkMode mode, VALUE held)
{
    struct ImagesFromImageList_Args args = { imagelist, linked, NULL, mode, held };
    int state = 0;

    *linked = rb_ary_new();

    // An exception part way, such as an interrupt in rm_clone_image, would
    // leave the images linked to copies that the GC then frees.
    rb_protect(link_images, (VALUE)&args, &state);
    if (state)
    {
        if (args.images)
        {
            rm_split(args.images);
        }
        rb_jump_tag(state);
    }

    // The copies stay wrapped until all are linked, so that the GC still
    // frees them in the child of a fork made meanwhile.
    if (mode == LinkCopy)
    {
        take_copies(args.images, *linked);
    }

    return args.images;
}


/**
 * Call images_from_imagelist() so that it can be passed to rb_protect().
 *
 * No Ruby usage (internal function)
 *
 * @param arg a pointer to an ImagesFromImageList_Args, cast to a VALUE
 * @return nil, the result is stored in the argument
 * @see images_from_imagelist
 */
static VALUE
images_from_imagelist_protected(VALUE arg)
{
    struct ImagesFromImageList_Args *args = (struct ImagesFromImageList_Args *)arg;

    args->images = images_from_imagelist(args->imagelist, args->linked, args->mode, args->held);

    return Qnil;
}


// Return @images of the imagelist, raising unless it is an Array
static VALUE
imagelist_images(VALUE imagelist)
{
    VALUE images = rb_iv_get(imagelist, "@images");
    if (!RB_TYPE_P(images, T_ARRAY))
    {
        rb_raise(rb_eTypeError, "@images is not of type Array");
    }

    return images;
}


/**
 * return the # of images in an imagelist.
 *
 * No Ruby usage (internal function)
 *
 * @param imagelist the imagelist
 * @return the number of images
 */
static long
imagelist_length(VALUE imagelist)
{
    VALUE images = imagelist_images(imagelist);

    RB_GC_GUARD(images);

    return RARRAY_LEN(images);
}


/**
 * Raise exception if imagelist is empty.
 *
 * No Ruby usage (internal function)
 *
 * @param imagelist the imagelist
 * @return the number of images
 * @throw ArgError
 */
static long
check_imagelist_length(VALUE imagelist)
{
    long len = imagelist_length(imagelist);

    if (len == 0)
    {
        rb_raise(rb_eArgError, "no images in this image list");
    }

    return len;
}


/**
 * Push an image onto the end of the imagelist.
 *
 * No Ruby usage (internal function)
 *
 * @param imagelist the imagelist
 * @param image the image
 */
static void
imagelist_push(VALUE imagelist, VALUE image)
{
    rb_check_frozen(imagelist);
    rb_funcall(imagelist, rm_ID_push, 1, image);
}


static VALUE
sync_image_options_protected(VALUE arg)
{
    struct LinkedImages_Args *args = (struct LinkedImages_Args *)arg;

    rm_sync_image_options(args->image, args->info, args->image_ary);
    return Qnil;
}


static void
call_while_linked(VALUE (*fn)(VALUE), struct LinkedImages_Args *args, ExceptionInfo *exception)
{
    int state = 0;

    rb_protect(fn, (VALUE)args, &state);
    if (state)
    {
        rm_split(args->images);
        if (exception)
        {
            DestroyExceptionInfo(exception);
        }
        rb_jump_tag(state);
    }
}


static void
sync_linked_image_options(Image *images, Image *image, Info *info, VALUE image_ary, ExceptionInfo *exception)
{
    struct LinkedImages_Args args = { images, image, info, image_ary };

    call_while_linked(sync_image_options_protected, &args, exception);
}


/**
 * Analyzes the colors within a set of reference images and chooses a fixed number of colors to represent the set.
 * The goal of the algorithm is to minimize the difference between the input and output images while minimizing the processing time.
 *
 * @overload quantize(number_colors = 256, colorspace = Magick::UndefinedColorspace, dither = Magick::RiemersmaDitherMethod, tree_depth = 0, measure_error = false)
 *   @param number_colors [Numeric] the maximum number of colors to use in the output images.
 *   @param colorspace [Magick::ColorspaceType] the colorspace to quantize in. The default quantizes
 *     an sRGB image in its own colorspace.
 *   @param dither [Magick::DitherMethod, Boolean] a DitherMethod value. true means
 *     Magick::RiemersmaDitherMethod and false means NoDitherMethod.
 *   @param tree_depth [Numeric] specify the tree depth to use while quantizing.
 *   @param measure_error [Boolean] calculate quantization errors when quantizing the image.
 *   @return [Magick::ImageList] a new ImageList with quantized images
 *   @note Sets +@scene+ to the same value as +self.scene+
 */
VALUE
ImageList_quantize(int argc, VALUE *argv, VALUE self)
{
    Image *new_images;
    Image *new_image;
    QuantizeInfo quantize_info;
    ExceptionInfo *exception;
    VALUE new_imagelist, scene;

    GetQuantizeInfo(&quantize_info);

    switch (argc)
    {
        case 5:
            quantize_info.measure_error = (MagickBooleanType) RTEST(argv[4]);
        case 4:
            quantize_info.tree_depth = (unsigned long)NUM2INT(argv[3]);
        case 3:
#if defined(IMAGEMAGICK_7)
            if (rb_obj_is_kind_of(argv[2], Class_DitherMethod))
            {
                VALUE_TO_ENUM(argv[2], quantize_info.dither_method, DitherMethod);
            }
            else
            {
                quantize_info.dither_method = RTEST(argv[2]) ? RiemersmaDitherMethod : NoDitherMethod;
            }
#else
            if (rb_obj_is_kind_of(argv[2], Class_DitherMethod))
            {
                VALUE_TO_ENUM(argv[2], quantize_info.dither_method, DitherMethod);
                quantize_info.dither = (MagickBooleanType)(quantize_info.dither_method != NoDitherMethod);
            }
            else
            {
                quantize_info.dither = (MagickBooleanType) RTEST(argv[2]);
            }
#endif
        case 2:
            VALUE_TO_ENUM(argv[1], quantize_info.colorspace, ColorspaceType);
        case 1:
            quantize_info.number_colors = NUM2ULONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 5)", argc);
            break;
    }


    // Convert image array to a sequence of copies to quantize.
    VALUE linked;
    new_images = images_from_imagelist(self, &linked, LinkCopy);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(quantize_call, QuantizeImages, &quantize_info, new_images, exception);
#else
    DECLARE_GVL_CALL(quantize_call, QuantizeImages, &quantize_info, new_images);
#endif
    quantize_call.read_each(linked).destroy(new_images).release(exception).run<void>();
    RB_GC_GUARD(linked);
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);
#if defined(IMAGEMAGICK_6)
    rm_check_image_exception(new_images, DestroyOnError);
#endif

    // Create new ImageList object, convert mapped image sequence to images,
    // append to images array.
    new_imagelist = ImageList_new();
    while ((new_image = RemoveFirstImageFromList(&new_images)))
    {
        imagelist_push(new_imagelist, rm_image_new(new_image));
    }

    // Set @scene in new ImageList object to same value as in self.
    scene = rb_iv_get(self, "@scene");
    rb_iv_set(new_imagelist, "@scene", scene);

    RB_GC_GUARD(new_imagelist);
    RB_GC_GUARD(scene);

    return new_imagelist;
}


/**
 * Reduce the colors used in the image list to the set of colors in +remap_image+.
 *
 * @overload remap(remap_image = nil, dither_method = Magick::RiemersmaDitherMethod)
 *   @param remap_image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param dither_method [Magick::DitherMethod] a DitherMethod value.
 *   @return [Magick::ImageList] self
 *   @note Modifies images in-place.
 */
VALUE
ImageList_remap(int argc, VALUE *argv, VALUE self)
{
    Image *images, *remap_image = NULL;
    VALUE remap_obj = Qnil;
    QuantizeInfo quantize_info;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    if (argc > 0 && argv[0] != Qnil)
    {
        remap_obj = rm_cur_image(argv[0]);
        remap_image = rm_check_readable(remap_obj);
    }

    GetQuantizeInfo(&quantize_info);

    if (argc > 1)
    {
        VALUE_TO_ENUM(argv[1], quantize_info.dither_method, DitherMethod);
#if defined(IMAGEMAGICK_6)
        quantize_info.dither = MagickTrue;
#endif
    }
    if (argc > 2)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
    }

    VALUE linked;
    check_images(self, rm_check_frozen);
    images = images_from_imagelist(self, &linked, LinkChange, remap_obj);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, RemapImages, &quantize_info, images, remap_image, exception);
    call.update_each(linked).read(remap_obj).split(images).release(exception).run<void>();
    rm_split(images);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, RemapImages, &quantize_info, images, remap_image);
    call.update_each(linked).read(remap_obj).split(images).run<void>();
    rm_split(images);
    rm_check_image_exception(images, RetainOnError);
#endif

    RB_GC_GUARD(linked);
    RB_GC_GUARD(remap_obj);

    return self;
}


/**
 * Return the imagelist as a blob (a String).
 *
 * @overload to_blob
 *
 * @overload to_blob
 *   Runs an info parm block if present - the user can specify the image format and depth
 *   @yield [info]
 *   @yieldparam info [Magick::Image::Info]
 *
 * @return [String] the blob
 */
VALUE
ImageList_to_blob(VALUE self)
{
    Image *images, *image;
    Info *info;
    VALUE info_obj;
    VALUE blob_str;
    void *blob = NULL;
    size_t length = 0;
    ExceptionInfo *exception;

    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    // Convert the images array to an images sequence.
    VALUE linked;
    check_images(self, rm_check_writable);
    images = images_from_imagelist(self, &linked, LinkWrite);

    exception = AcquireExceptionInfo();
    SetImageInfo(info, MagickTrue, exception);
    rm_check_exception(exception, images, RetainOnError);

    if (*info->magick != '\0')
    {
        Image *img;
        for (img = images; img; img = GetNextImageInList(img))
        {
            strlcpy(img->magick, info->magick, sizeof(img->magick));
        }
    }

    for (image = images; image; image = GetNextImageInList(image))
    {
        sync_linked_image_options(images, image, info, linked, exception);
    }

    // Unconditionally request multi-images support. The worst that
    // can happen is that there's only one image or the format
    // doesn't support multi-image files.
    info->adjoin = MagickTrue;
    DECLARE_GVL_CALL(call, ImagesToBlob, info, images, &length, exception);
    blob = call.update_each(linked).read(info_obj).split(images).release(exception).free_result().run<void *>();
    if (blob && exception->severity >= ErrorException)
    {
        magick_free((void*)blob);
        blob = NULL;
        length = 0;
    }
    rm_split(images);
    RB_GC_GUARD(linked);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);


    if (length == 0 || !blob)
    {
        return Qnil;
    }

    blob_str = rb_str_new((const char *)blob, (long)length);
    magick_free((void*)blob);

    RB_GC_GUARD(info_obj);
    RB_GC_GUARD(blob_str);

    return blob_str;
}


/**
 * Write all the images to the specified file. If the file format supports
 * multi-image files, and the 'images' array contains more than one image, then
 * the images will be written as a single multi-image file. Otherwise each image
 * will be written to a separate file.
 *
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @param file [File, String] the file
 */
VALUE
ImageList_write(VALUE self, VALUE file)
{
    Image *images, *img;
    Info *info;
    const MagickInfo *m;
    VALUE info_obj;
    unsigned long scene;
    ExceptionInfo *exception;

    info_obj = rm_info_new();
    info = rm_info_get(info_obj);


    if (TYPE(file) == T_FILE)
    {
        rb_io_t *fptr;

        // Ensure file is open - raise error if not
        GetOpenFile(file, fptr);
        rb_io_check_writable(fptr);

        add_format_prefix(info, rm_io_path(file));
#if defined(_WIN32) && !defined(IMAGEMAGICK_GREATER_THAN_EQUAL_7_1_2)
        SetImageInfoFile(info, NULL);
#else
        SetImageInfoFile(info, rb_io_stdio_file(fptr));
#endif
    }
    else
    {
        add_format_prefix(info, file);
        SetImageInfoFile(info, NULL);
    }

    // Convert the images array to an images sequence.
    VALUE linked;
    check_images(self, rm_check_writable);
    images = images_from_imagelist(self, &linked, LinkWrite);

    // Copy the filename into each image. Set a scene number to be used if
    // writing multiple files. (Ref: ImageMagick's utilities/convert.c
    for (scene = 0, img = images; img; img = GetNextImageInList(img))
    {
        img->scene = scene++;
        strlcpy(img->filename, info->filename, sizeof(img->filename));
    }

    // Find out if the format supports multi-images files.
    exception = AcquireExceptionInfo();
    SetImageInfo(info, MagickTrue, exception);
    rm_check_exception(exception, images, RetainOnError);

    m = GetMagickInfo(info->magick, exception);
    rm_check_exception(exception, images, RetainOnError);
#if defined(IMAGEMAGICK_6)
    DestroyExceptionInfo(exception);
    exception = NULL;
#endif

    // Tell WriteImage if we want a multi-images file.
    if (GetImageListLength(images) > 1L && m && GetMagickAdjoin(m))
    {
        info->adjoin = MagickTrue;
    }

    for (img = images; img; img = GetNextImageInList(img))
    {
        sync_linked_image_options(images, img, info, linked, exception);
#if defined(IMAGEMAGICK_7)
        DECLARE_GVL_CALL(call, WriteImage, info, img, exception);
        call.update_each(linked).read(info_obj).split(images).release(exception);
        call.keep_thread(info->file != NULL).run<void>();
        rm_check_exception(exception, img, RetainOnError);
#else
        DECLARE_GVL_CALL(call, WriteImage, info, img);
        call.update_each(linked).read(info_obj).split(images);
        call.keep_thread(info->file != NULL).run<void>();
        // images will be split before raising an exception
        rm_check_image_exception(images, RetainOnError);
#endif
        if (info->adjoin)
        {
            break;
        }
    }

#if defined(IMAGEMAGICK_7)
    DestroyExceptionInfo(exception);
#endif

    rm_split(images);
    RB_GC_GUARD(linked);

    RB_GC_GUARD(info_obj);

    return self;
}
