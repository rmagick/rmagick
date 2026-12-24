/**
 * Utility functions.
 *
 * Copyright (c) 2002 - 2009 Timothy P. Hunter
 * Copyright (c) 2009 -      Benjamin Thomas and Omer Bar-or
 * Copyright (c) 2009 -      RMagick contributors
 *
 * @file     rmutil.cpp
 * @author   Tim Hunter
 */

#include "rmagick.h"
#include <errno.h>
#include <cmath>
#if defined(_WIN32)
#include <Windows.h>
#else
#include <pthread.h>
#endif

static VALUE rescue_not_str(VALUE, VALUE ATTRIBUTE_UNUSED) ATTRIBUTE_NORETURN;
static void handle_exception(ExceptionInfo *, Image *, ErrorRetention);

#if defined(IMAGEMAGICK_7)
DEFINE_GVL_STUB3(TransformImageColorspace, Image *, const ColorspaceType, ExceptionInfo *);
#else
DEFINE_GVL_STUB2(TransformImageColorspace, Image *, const ColorspaceType);
#endif

DEFINE_GVL_STUB5(CloneImage, const Image *, const size_t, const size_t, const MagickBooleanType, ExceptionInfo *);


/**
 * ImageMagick safe version of malloc.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Use when managing memory that ImageMagick may have allocated or may free.
 *   - If malloc fails, it raises an exception.
 *   - magick_safe_malloc prevents exceptions caused by integer overflow.
 *
 * @param count the number of quantum elements to allocate
 * @param quantum the number of bytes in each quantum
 * @return a pointer to a block of memory that is at least count*quantum
 */
void *
magick_safe_malloc(const size_t count, const size_t quantum)
{
    void *ptr;

    ptr = AcquireQuantumMemory(count, quantum);
    if (!ptr)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    return ptr;
}


/**
 * ImageMagick version of malloc.
 *
 * No Ruby usage (internal function)
 *
 * @param size the size of memory to allocate
 * @return pointer to a block of memory
 */
void *
magick_malloc(const size_t size)
{
    void *ptr;
    ptr = AcquireMagickMemory(size);
    if (!ptr)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

    return ptr;
}


/**
 * ImageMagick version of free.
 *
 * No Ruby usage (internal function)
 *
 * @param ptr pointer to the existing block of memory
 */
void
magick_free(void *ptr)
{
    RelinquishMagickMemory(ptr);
}


/**
 * Make a copy of a string in malloc'd memory.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Any existing string pointed to by *new_str is freed.
 *   - CloneString asserts if no memory. No need to check its return value.
 *
 * @param new_str pointer to the new string
 * @param str the string to copy
 */
void
 magick_clone_string(char **new_str, const char *str)
{
    CloneString(new_str, str);
}


/**
 * Compare s1 and s2 ignoring case.
 *
 * No Ruby usage (internal function)
 *
 * @param s1 the first string
 * @param s2 the second string
 * @return same as strcmp(3)
 */
int
rm_strcasecmp(const char *s1, const char *s2)
{
    while (*s1 && *s2)
    {
        if (toupper(*s1) != toupper(*s2))
        {
            break;
        }
        s1 += 1;
        s2 += 1;
    }
    return (int)(*s1 - *s2);
}


/**
 * Compare s1 and s2 ignoring case.
 *
 * No Ruby usage (internal function)
 *
 * @param s1 the first string
 * @param s2 the second string
 * @param n number of characters to compare
 * @return same as strcmp(3)
 */
int
rm_strncasecmp(const char *s1, const char *s2, size_t n)
{
    if (n == 0)
    {
        return 0;
    }
    while (toupper(*s1) == toupper(*s2))
    {
        if (--n == 0 || *s1 == '\0')
        {
            return 0;
        }
        s1 += 1;
        s2 += 1;
    }
    return (int)(*s1 - *s2);
}


/**
 * Get string length.
 *
 * No Ruby usage (internal function)
 *
 * @param str the string
 * @param strsz the maximum number of characters
 * @return same as strnlen_s()
 */
size_t
rm_strnlen_s(const char *str, size_t strsz)
{
    size_t length = 0;
    while(*str && length < strsz)
    {
        str++;
        length++;
    }
    return length;
}


/**
 * Return true if the option is one that ImageMagick runs through InterpretImageProperties().
 * The Info has the escaped text of such an option, so that the image gets the text as it is.
 *
 * No Ruby usage (internal function)
 *
 * @param key the option key
 * @return true if ImageMagick interprets the option, otherwise false
 */
bool
rm_is_interpreted_option(const char *key)
{
    return rm_strcasecmp(key, "caption") == 0 || rm_strcasecmp(key, "comment") == 0 || rm_strcasecmp(key, "label") == 0;
}


/**
 * Escape the characters that InterpretImageProperties() interprets, so that it returns the text
 * as it is. The blanks are escaped because it skips those at the beginning of the text.
 *
 * No Ruby usage (internal function)
 *
 * @param text the text
 * @return the escaped text as a String
 * @see rm_unescape_property_text
 */
VALUE
rm_escape_property_text(const char *text)
{
    VALUE str = rb_str_buf_new(2 * strlen(text));
    char *escaped = RSTRING_PTR(str);

    for (; *text != '\0'; text++)
    {
        char c = *text;

        // A backslash before a line break itself would remove it.
        if (c == '\n' || c == '\r')
        {
            *escaped++ = '\\';
            c = c == '\n' ? 'n' : 'r';
        }
        else if (c == '\\' || c == '%' || c == '&' || c == '@' || isspace((int) ((unsigned char) c)))
        {
            *escaped++ = '\\';
        }
        *escaped++ = c;
    }
    rb_str_set_len(str, escaped - RSTRING_PTR(str));
    return str;
}


/**
 * Undo rm_escape_property_text().
 *
 * No Ruby usage (internal function)
 *
 * @param escaped the escaped text
 * @return the text as a String
 */
VALUE
rm_unescape_property_text(const char *escaped)
{
    VALUE str = rb_str_buf_new(strlen(escaped));
    char *text = RSTRING_PTR(str);

    for (; *escaped != '\0'; escaped++)
    {
        char c = *escaped;

        if (c == '\\' && escaped[1] != '\0')
        {
            escaped++;
            c = *escaped == 'n' ? '\n' : *escaped == 'r' ? '\r' : *escaped;
        }
        *text++ = c;
    }
    rb_str_set_len(str, text - RSTRING_PTR(str));
    return str;
}


/**
 * Return true if InterpretImageProperties() would read a file the string names, that is, if its
 * first non-blank character is '@', or if it contains a %[fx:...], %[hex:...] or %[pixel:...]
 * escape whose expression begins with '@'.
 *
 * ImageMagick 7 reads such an expression from the file it names, with no blank skipped before
 * the '@'. It also interprets a %[...] inside an fx expression, even after "%%" since '%' is the
 * modulo operator there, so every "%[" in the string is checked. The prefixes are compared with
 * LocaleNCompare() as ImageMagick does. ImageMagick 6 does not read these expressions, but the
 * check is the same for both.
 *
 * No Ruby usage (internal function)
 *
 * @param str the string
 * @return true if the string names a file to read, otherwise false
 */
bool
rm_has_file_reference(const char *str)
{
    const char *p;

    p = str;
    while (isspace((int) ((unsigned char) *p)))
    {
        p++;
    }
    if (*p == '@')
    {
        return true;
    }

    for (p = strstr(str, "%["); p != NULL; p = strstr(p + 2, "%["))
    {
        if (LocaleNCompare(p + 2, "fx:@", 4) == 0
            || LocaleNCompare(p + 2, "hex:@", 5) == 0
            || LocaleNCompare(p + 2, "pixel:@", 7) == 0)
        {
            return true;
        }
    }
    return false;
}


/**
 * Raise exception if array too short.
 *
 * No Ruby usage (internal function)
 *
 * @param ary the array
 * @param len the minimum length
 * @throw IndexError
 */
void
rm_check_ary_len(VALUE ary, long len)
{
    if (RARRAY_LEN(ary) < len)
    {
        rb_raise(rb_eIndexError, "not enough elements in array - expecting %ld, got %ld",
                        len, (long)RARRAY_LEN(ary));
    }
}


/**
 * Raise exception if ary argument was invalid type
 *
 * No Ruby usage (internal function)
 *
 * @param ary the array
 * @return the array that is converted type of argument object if needed
 * @throw TypeError
 */
VALUE
rm_check_ary_type(VALUE ary)
{
    VALUE checked = rb_check_array_type(ary);
    if (NIL_P(checked))
    {
        rb_raise(rb_eTypeError, "wrong argument type %" RMIsVALUE " was given. (must respond to :to_ary)", rb_obj_class(ary));
    }
    return checked;
}


/**
 * Check the receiver and the argument of initialize_copy as
 * Object#initialize_copy does.
 *
 * No Ruby usage (internal function)
 *
 * @param self the copy
 * @param orig the original object
 * @return false if self is orig, true otherwise
 */
bool
rm_check_init_copy(VALUE self, VALUE orig)
{
    if (self == orig)
    {
        return false;
    }
    rb_check_frozen(self);
    if (rb_obj_class(self) != rb_obj_class(orig))
    {
        rb_raise(rb_eTypeError, "initialize_copy should take same class object");
    }
    return true;
}


/**
 * Raise an error if the image has been destroyed or a call in flight is changing it.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the image
 * @return the C image structure for the image
 * @throw DestroyedImageError
 * @throw RuntimeError if a call in flight is changing the image
 */
Image *
rm_check_readable(VALUE obj)
{
    Image *image;

    image = rm_image_get(obj);
    if (!image)
    {
        rb_raise(Class_DestroyedImageError, "destroyed image");
    }
    rm_gvl_check_readable(obj);

    return image;
}


/**
 * Raise an error if the image has been destroyed or a call in flight is using it.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the image
 * @return the C image structure for the image
 * @throw DestroyedImageError
 * @throw RuntimeError if a call in flight is using the image
 */
Image *
rm_check_writable(VALUE obj)
{
    Image *image = rm_check_readable(obj);
    rm_gvl_check_writable(obj);
    return image;
}


/**
 * Raise an error if the image has been destroyed, is frozen or a call in flight is using it.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the image
 * @return the C image structure for the image
 */
Image *
rm_check_frozen(VALUE obj)
{
    Image *image;

    image = rm_image_get(obj);
    if (!image)
    {
        rb_raise(Class_DestroyedImageError, "destroyed image");
    }
    rb_check_frozen(obj);
    rm_gvl_check_writable(obj);
    return image;
}


/**
 * Overrides freeze in classes that can't be frozen.
 *
 * No Ruby usage (internal function)
 *
 * @raise [TypeError]
 */
VALUE
rm_no_freeze(VALUE obj)
{
    rb_raise(rb_eTypeError, "can't freeze %s", rb_class2name(CLASS_OF(obj)));
}


/**
 * Overrides freeze in classes whose objects a call can change.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the object
 * @return obj
 * @raise [RuntimeError] if a call in another fiber or thread is changing obj
 */
VALUE
rm_freeze(VALUE obj)
{
    rm_gvl_check_readable(obj);
    return rb_call_super(0, NULL);
}


/**
 * Supply our own version of the "obsolete" rb_str2cstr.
 *
 * The argument is taken by reference because StringValue may replace it. When
 * the argument is not a String but responds to #to_str, StringValue converts
 * it and the String it produces is referenced by nothing but the variable it
 * is stored in. Writing that String back into the caller's variable is what
 * keeps it - and therefore the buffer the returned pointer addresses - alive
 * for as long as the caller can see it. Taking the argument by value would
 * leave the String unreferenced the moment this function returns, and the GC
 * would be free to recycle it out from under the pointer.
 *
 * Callers must still RB_GC_GUARD the variable after their last use of the
 * pointer whenever the GC can run in between - that is, whenever they release
 * the GVL or call into Ruby.
 *
 * No Ruby usage (internal function)
 *
 * @param str pointer to the Ruby string, updated in place if it is converted
 * @param len pointer to a size_t in which to store the number of characters
 * @return a C string version of str
 */
char *
rm_str2cstr(VALUE *str, size_t *len)
{
    StringValue(*str);
    if (len)
    {
        *len = (size_t)RSTRING_LEN(*str);
    }
    return RSTRING_PTR(*str);
}


/**
 * Same as rm_str2cstr, but for arguments that name a file. Use this one for a
 * pathname and rm_str2cstr for a blob.
 *
 * ImageMagick keeps a pathname in a fixed-size buffer and reads it back as a
 * NUL-terminated C string, so a NUL byte in the middle of the argument would
 * cut the pathname short and the file opened or created would not be the one
 * the caller named. Ruby's own file methods reject such a pathname; going
 * through StringValueCStr makes these do the same.
 *
 * No Ruby usage (internal function)
 *
 * @param str pointer to the Ruby string, updated in place if it is converted
 * @param len pointer to a size_t in which to store the number of characters
 * @return a C string version of str
 * @throw ArgumentError if str contains a NUL byte
 * @see rm_str2cstr for why the argument is taken by reference
 */
char *
rm_path2cstr(VALUE *str, size_t *len)
{
    char *path = StringValueCStr(*str);

    if (len)
    {
        *len = (size_t)RSTRING_LEN(*str);
    }
    return path;
}


/**
 * Called when `rb_str_to_str' raises an exception.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the argument
 * @return 0
 * @throw TypeError
 */
static VALUE
rescue_not_str(VALUE arg, VALUE raised_exc ATTRIBUTE_UNUSED)
{
    rb_raise(rb_eTypeError, "argument must be a number or a string in the form 'NN%%' (%s given)",
            rb_class2name(CLASS_OF(arg)));
}


/**
 * Return a double between 0.0 and max (the second argument), inclusive. If the
 * argument is a number convert to a Float object, otherwise it's supposed to be
 * a string in the form * "NN%". Convert to a number and then to a Float.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the argument
 * @param max the maximum allowed value
 * @param only_positive Accept whether only positive numbers?
 * @return a double
 */
double
rm_percentage2(VALUE arg, double max, bool only_positive)
{
    double pct;

    if (!rm_check_num2dbl(arg))
    {
        pct = rm_str_to_pct(arg, only_positive) * max;
    }
    else
    {
        pct = NUM2DBL(arg);
        if (pct < 0.0 && only_positive)
        {
            rb_raise(rb_eArgError, "percentages may not be negative (got `%g')", pct);
        }
    }

    return pct;
}


/**
 * Return a double between 0.0 and max (the second argument), inclusive. If the
 * argument is a number convert to a Float object, otherwise it's supposed to be
 * a string in the form * "NN%". Convert to a number and then to a Float.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the argument
 * @param max the maximum allowed value
 * @return a double
 */
double
rm_percentage(VALUE arg, double max)
{
    return rm_percentage2(arg, max, true);
}


/**
 * Return 0 if rb_num2dbl doesn't raise an exception.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the object to convert to a double
 * @return 0
 */
static VALUE
check_num2dbl(VALUE obj)
{
    rb_num2dbl(obj);
    return INT2FIX(1);
}


/**
 * Called if rb_num2dbl raises an exception.
 *
 * No Ruby usage (internal function)
 *
 * @param ignored a Ruby object (unused)
 * @return 0
 */
static VALUE
rescue_not_dbl(VALUE ignored ATTRIBUTE_UNUSED, VALUE raised_exc ATTRIBUTE_UNUSED)
{
    return INT2FIX(0);
}


/**
 * Return 1 if the object can be converted to a double, 0 otherwise.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the object
 * @return 1 or 0
 */
int
rm_check_num2dbl(VALUE obj)
{
    if (FIXNUM_P(obj) || RB_FLOAT_TYPE_P(obj))
    {
        return 1;
    }
    return FIX2INT(rb_rescue(RESCUE_FUNC(check_num2dbl), obj, RESCUE_EXCEPTION_HANDLER_FUNC(rescue_not_dbl), (VALUE)0));
}


/**
 * Given a string in the form NN% return the corresponding double.
 *
 * No Ruby usage (internal function)
 *
 * @param str the string
 * @param only_positive Accept whether only positive numbers?
 * @return a double
 */
double
rm_str_to_pct(VALUE str, bool only_positive)
{
    long pct;
    char *pct_str, *end;

    str = rb_rescue(RESCUE_FUNC(rb_str_to_str), str, RESCUE_EXCEPTION_HANDLER_FUNC(rescue_not_str), str);
    pct_str = StringValueCStr(str);
    errno = 0;
    pct = strtol(pct_str, &end, 10);

    if (errno == ERANGE)
    {
        rb_raise(rb_eRangeError, "`%s' out of range", pct_str);
    }
    if (*end != '%')
    {
        rb_raise(rb_eArgError, "expected percentage, got `%s'", pct_str);
    }
    if (pct < 0L && only_positive)
    {
        rb_raise(rb_eArgError, "percentages may not be negative (got `%s')", pct_str);
    }

    return pct / 100.0;
}


/**
 * If the argument is a number, convert it to a double. Otherwise it's supposed
 * to be a string in the form 'NN%'.  Return a percentage of QuantumRange.
 *
 * No Ruby usage (internal function)
 *
 * @param fuzz_arg the fuzz argument
 * @return a double
 * @see Image_fuzz
 * @see Image_fuzz_eq
 */
double
rm_fuzz_to_dbl(VALUE fuzz_arg)
{
    return rm_percentage(fuzz_arg, QuantumRange);
}


/**
 * Convert an application-supplied number to a Quantum. If the object is a Float,
 * truncate it before converting. A value outside 0 to QuantumRange is clamped
 * as ClampToQuantum does, so it is kept as is with HDRI. With HDRI, an Integer
 * of any size is accepted, as rm_quantum2num returns one.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Ruby says that 2147483647.5 doesn't fit into an unsigned long. If you
 *     truncate it, it works.
 *   - Should use this only when the input value is possibly subject to this
 *     problem.
 *
 * @param obj the application-supplied number
 * @return a Quantum
 */
Quantum
rm_app2quantum(VALUE obj)
{
    VALUE v = obj;
    MagickRealType value;

    if (FIXNUM_P(obj))
    {
        long n = FIX2LONG(obj);
        if (n >= 0 && (unsigned long) n <= QuantumRange)
        {
            return (Quantum) n;
        }
    }

    if (TYPE(obj) == T_FLOAT)
    {
        v = rb_Integer(obj);
    }
    v = rb_to_int(v);

#if defined(MAGICKCORE_HDRI_SUPPORT)
    value = (MagickRealType) NUM2DBL(v);
#else
    if (FIXNUM_P(v) ? FIX2LONG(v) < 0 : RBIGNUM_NEGATIVE_P(v))
    {
#if MAGICKCORE_QUANTUM_DEPTH == 64
        value = (MagickRealType) NUM2LL(v);
#else
        value = (MagickRealType) NUM2INT(v);
#endif
    }
    else
    {
#if MAGICKCORE_QUANTUM_DEPTH == 64
        value = (MagickRealType) NUM2ULL(v);
#else
        value = (MagickRealType) NUM2UINT(v);
#endif
    }
#endif

    return ClampToQuantum(value);
}


#if defined(MAGICKCORE_HDRI_SUPPORT)
/**
 * Convert a Quantum of HDRI to a Ruby Integer, truncating it toward zero.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - NaN and infinity are 0, since an Integer cannot hold them.
 *   - The value is a double, so that a sum computed from Quantums keeps its
 *     precision.
 *
 * @param value the Quantum
 * @return a Ruby Integer
 */
VALUE
rm_quantum2num(double value)
{
    if (!std::isfinite(value))
    {
        return INT2FIX(0);
    }
    if (fabs(value) < 9223372036854775808.0)
    {
        return LL2NUM((long long) value);
    }
    return rb_dbl2big(value);
}
#endif


/**
 * Returns a pointer to an image structure initialized to default values
 *
 * No Ruby usage (internal function)
 *
 * @param info the info
 * @return the created image
 */
Image *
rm_acquire_image(ImageInfo *info)
{
#if defined(IMAGEMAGICK_7)
    Image *new_image;
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();
    new_image = AcquireImage(info, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
    return new_image;
#else
    return AcquireImage(info);
#endif
}


/**
 * Send the "cur_image" method to the object. If 'img' is an ImageList, then
 * cur_image is self[\@scene]. If 'img' is an image, then cur_image is simply
 * 'self'.
 *
 * No Ruby usage (internal function)
 *
 * @param img the object
 * @return the return value from "cur_image"
 */
VALUE
rm_cur_image(VALUE img)
{
    return rb_funcall(img, rm_ID_cur_image, 0);
}


/**
 * Map the color intensity in a colorspace to a named color.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param color the color intensity as a PixelColor
 * @param colorspace the colorspace of the color intensity
 * @return the named color as a String
 */
static VALUE
pixelcolor_to_color_name(Image *image, PixelColor *color, ColorspaceType colorspace)
{
    MagickPixel mpp;
    char tuple[MaxTextExtent];

#if defined(IMAGEMAGICK_7)
    mpp = *color;
    mpp.alpha_trait = BlendPixelTrait;
#else
    rm_init_magickpixel(image, &mpp);
    mpp.red = GetPixelRed(color);
    mpp.green = GetPixelGreen(color);
    mpp.blue = GetPixelBlue(color);
    mpp.opacity = GetPixelOpacity(color);
    mpp.index   = (MagickRealType) 0.0;
    mpp.matte = MagickTrue;
#endif
    mpp.colorspace = colorspace;
    mpp.depth = image->depth;

    GetColorTuple(&mpp, MagickTrue, tuple);

    return rb_str_new2(tuple);
}


/**
 * Map the color intensity to a named color.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param color the color intensity as a PixelColor
 * @return the named color as a String
 * @see rm_pixelcolor_to_color_name_info
 */
VALUE
rm_pixelcolor_to_color_name(Image *image, PixelColor *color)
{
    return pixelcolor_to_color_name(image, color, image->colorspace);
}


/**
 * Map the color intensity to a named color in sRGB, whatever the colorspace of the
 * image is.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - A color in CMYK is converted to sRGB first. ImageMagick 7 keeps a CMYK
 *     color name in CMYK.
 *
 * @param image the image
 * @param color the color intensity as a PixelColor
 * @return the named color as a String
 * @see rm_pixelcolor_to_color_name
 */
VALUE
rm_srgb_pixelcolor_to_color_name(Image *image, PixelColor *color)
{
    PixelColor srgb_color = *color;

#if defined(IMAGEMAGICK_7)
    rm_pixelinfo_cmyk_to_rgb(&srgb_color);
#endif
    return pixelcolor_to_color_name(image, &srgb_color, sRGBColorspace);
}


/**
 * Map the color intensity to a named color in sRGB, as
 * rm_srgb_pixelcolor_to_color_name does.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Create an Image from the Info to use the depth of the Info, and then
 *     destroy the Image.
 *
 * @param info the info
 * @param color the color intensity as a PixelColor
 * @return the named color as a String
 * @see rm_srgb_pixelcolor_to_color_name
 */
VALUE
rm_pixelcolor_to_color_name_info(Info *info, PixelColor *color)
{
    Image *image;
    VALUE color_name;

    image = rm_acquire_image(info);
    if (!image)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue.");
    }

#if defined(IMAGEMAGICK_7)
    image->alpha_trait = UndefinedPixelTrait;
#else
    image->matte = MagickFalse;
#endif

    color_name = rm_srgb_pixelcolor_to_color_name(image, color);
    DestroyImage(image);

    return color_name;
}

/**
 * Initializes the MagickPixel structure.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param pp the MagickPixel
 */
void
rm_init_magickpixel(const Image *image, MagickPixel *pp)
{
#if defined(IMAGEMAGICK_7)
    GetPixelInfo(image, pp);
#else
    GetMagickPixelPacket(image, pp);
#endif
}

/**
 * Initializes the MagickPixel structure to the specified color.
 *
 * No Ruby usage (internal function)
 *
 * @param pp the MagickPixel
 * @param color the color
 */
void
rm_set_magickpixel(MagickPixel *pp, const char *color)
{
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    QueryColorCompliance(color, AllCompliance, pp, exception);
#else
    QueryMagickColor(color, pp, exception);
#endif
    // This exception is ignored because the color comes from places where we control
    // the value and it is very unlikely that an exception will be thrown.
    DestroyExceptionInfo(exception);
}

/**
 * Write a temporary copy of the image to the IM registry.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - The `temp_name' argument must point to a char array of size
 *     MaxTextExtent.
 *
 * @param image the image
 * @param temp_name the temporary name to use
 * @param temp_name_l the length of temp_name
 * @return the "filename" of the registered image
 */
void
rm_write_temp_image(Image *image, char *temp_name, size_t temp_name_l)
{
    static std::atomic<unsigned long> last_id(0);
    MagickBooleanType okay;
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();

    snprintf(temp_name, temp_name_l, "mpri:rmagick-%lu", ++last_id);

    // Omit "mpri:" from filename to form the key
    okay = (MagickBooleanType)SetImageRegistry(ImageRegistryType, temp_name+5, image, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
    if (!okay)
    {
        rb_raise(rb_eRuntimeError, "SetImageRegistry failed.");
    }
}


//! the arguments of write_temp_image
struct WriteTempImageArgs
{
    Image *image; /**< the image to register */
    char *temp_name; /**< the buffer for its name */
    size_t temp_name_l; /**< the length of temp_name */
};

static VALUE
write_temp_image(VALUE arg)
{
    struct WriteTempImageArgs *args = (struct WriteTempImageArgs *)arg;

    rm_write_temp_image(args->image, args->temp_name, args->temp_name_l);
    return Qnil;
}

static VALUE
destroy_temp_image_copy(VALUE image)
{
    DestroyImageList((Image *)image);
    return Qnil;
}


/**
 * Register a copy of a temporary image under a new name.
 *
 * No Ruby usage (internal function)
 *
 * @param temp_name the name of the temporary image
 * @param new_name the buffer for the name of the copy
 * @param new_name_l the length of new_name
 * @return false if the registry has no image of temp_name
 */
bool
rm_copy_temp_image(const char *temp_name, char *new_name, size_t new_name_l)
{
    ExceptionInfo *exception;
    Image *image;
    struct WriteTempImageArgs args;

    exception = AcquireExceptionInfo();
    image = (Image *)GetImageRegistry(ImageRegistryType, temp_name+5, exception);
    DestroyExceptionInfo(exception);
    if (!image)
    {
        return false;
    }

    args.image = image;
    args.temp_name = new_name;
    args.temp_name_l = new_name_l;
    rb_ensure(write_temp_image, (VALUE)&args, destroy_temp_image_copy, (VALUE)image);
    return true;
}


/**
 * Delete the temporary image from the registry.
 *
 * No Ruby usage (internal function)
 *
 * @param temp_name the name of temporary image in the registry.
 */
void
rm_delete_temp_image(char *temp_name)
{
    MagickBooleanType okay = DeleteImageRegistry(temp_name+5);

    if (!okay && !rb_during_gc())
    {
        rb_warn("DeleteImageRegistry failed for `%s'", temp_name);
    }
}


/**
 * Create a new ImageMagickError object and raise an exception.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - This funky technique allows me to safely add additional information to
 *     the ImageMagickError object in both 1.6.8 and 1.8.0.
 *
 * @param msg the error message
 * @throw ImageMagickError
 * @see www.ruby_talk.org/36408.
 */
void
rm_magick_error(const char *msg)
{
    VALUE exc, mesg;

    mesg = rb_str_new2(msg);

    exc = rb_funcall(Class_ImageMagickError, rm_ID_new, 2, mesg, Qnil);
    rb_funcall(rb_cObject, rb_intern("raise"), 1, exc);

    RB_GC_GUARD(exc);
    RB_GC_GUARD(mesg);
}

#if defined(IMAGEMAGICK_7)
/**
 * Convert a color in CMYK to RGB with the formula of ConvertCMYKToRGB in
 * ImageMagick. A color in another colorspace is left as it is.
 *
 * No Ruby usage (internal function)
 *
 * @param pixel the pixel color to convert
 */
void
rm_pixelinfo_cmyk_to_rgb(PixelInfo *pixel)
{
    if (pixel->colorspace != CMYKColorspace)
    {
        return;
    }
    pixel->red   = ClampToQuantum(QuantumRange - (QuantumScale * pixel->red * (QuantumRange - pixel->black) + pixel->black));
    pixel->green = ClampToQuantum(QuantumRange - (QuantumScale * pixel->green * (QuantumRange - pixel->black) + pixel->black));
    pixel->blue  = ClampToQuantum(QuantumRange - (QuantumScale * pixel->blue * (QuantumRange - pixel->black) + pixel->black));
    pixel->black = 0;
    pixel->colorspace = sRGBColorspace;
}


/**
 * Sets the alpha channel of a pixel color
 *
 * No Ruby usage (internal function)
 *
 * @param pixel the Pixel
 * @param value the value
 */
void
rm_set_pixelinfo_alpha(PixelInfo *pixel, const MagickRealType value)
{
    pixel->alpha = value;
    if (value != (MagickRealType) OpaqueAlpha)
    {
        pixel->alpha_trait = BlendPixelTrait;
    }
}
#endif

/**
 * Initialize a new ImageMagickError object - store the "loc" string in the
 * magick_location instance variable.
 *
 * @overload initialize(msg, loc = nil)
 *   @param msg [String] the exception message
 *   @param loc [String] the location stored in the magick_location instance variable
 *   @return [Magick::ImageMagickError] self
 */
VALUE
ImageMagickError_initialize(int argc, VALUE *argv, VALUE self)
{
    VALUE super_argv[1] = {(VALUE)0};
    int super_argc = 0;
    VALUE extra = Qnil;

    switch(argc)
    {
        case 2:
            extra = argv[1];
        case 1:
            super_argv[0] = argv[0];
            super_argc = 1;
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
    }

    rb_call_super(super_argc, (const VALUE *)super_argv);
    rb_iv_set(self, "@" MAGICK_LOC, extra);

    RB_GC_GUARD(extra);

    return self;
}


/**
 * Backport GetImageProperty for pre-6.3.1 versions of ImageMagick.
 *
 * No Ruby usage (internal function)
 *
 * @param img the image
 * @param property the property name
 * @return the property value
 */
const char *
rm_get_property(const Image *img, const char *property)
{
#if defined(IMAGEMAGICK_7)
    const char *result;
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();
    result = GetImageProperty(img, property, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
    return result;
#else
    return GetImageProperty(img, property);
#endif
}


/**
 * Get a property that ImageMagick reads to draw a text, checking its size.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param property the name of the property
 * @return the property value
 * @throw ArgumentError if the value is too long
 */
const char *
rm_check_property_size(const Image *image, const char *property)
{
    // The calls that draw the text cannot be interrupted, and the value can come from an image file.
    static const size_t MAX_VALUE_SIZE = 1000;
    const char *value = rm_get_property(image, property);
    size_t size = value ? strlen(value) : 0;

    if (size > MAX_VALUE_SIZE)
    {
        rb_raise(rb_eArgError, "the %s property must not be longer than %" RMIuSIZE " bytes (%" RMIuSIZE " bytes given)",
                 property, MAX_VALUE_SIZE, size);
    }

    return value;
}


/**
 * Backport SetImageProperty for pre-6.3.1 versions of ImageMagick.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param property the property name
 * @param value the property value
 * @return true if successful, otherwise false
 */
MagickBooleanType
rm_set_property(Image *image, const char *property, const char *value)
{
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
    MagickBooleanType okay;

    exception = AcquireExceptionInfo();
    okay = SetImageProperty(image, property, value, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
    return okay;
#else
    return SetImageProperty(image, property, value);
#endif
}


/**
 * Assign the value of an option of the Info to an artifact in an image.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param option the option key
 * @param value the value that the Info has for the option
 */
static void
set_option_artifact(Image *image, const char *option, const char *value)
{
    VALUE text = Qnil;

    if (rm_is_interpreted_option(option))
    {
        text = rm_unescape_property_text(value);
        value = RSTRING_PTR(text);
    }

    MagickBooleanType okay = SetImageArtifact(image, option, value);
    RB_GC_GUARD(text);
    if (!okay)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
}


/**
 * If a "user" option is present in the Info, assign its value to a "user" artifact in each
 * image. Do the same with the options that ImageMagick interprets, since ImageMagick assigns
 * the escaped text to the artifacts of the images it makes.
 *
 * No Ruby usage (internal function)
 *
 * @param images a list of images
 * @param info the info
 */
void rm_set_option_artifacts(Image *images, Info *info)
{
    for (const char *option : { "user", "caption", "comment", "label" })
    {
        const char *value = GetImageOption(info, option);
        if (!value)
        {
            continue;
        }

        for (Image *image = GetFirstImageInList(images); image; image = GetNextImageInList(image))
        {
            set_option_artifact(image, option, value);
        }
    }
}


/**
 * Collect optional method arguments via Magick::OptionalMethodArguments.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Creates an instance of Magick::OptionalMethodArguments, then yields it
 *     to the block. The image is not changed; pass the result to
 *     rm_set_optional_arguments to set the artifacts on the image that the
 *     method uses.
 *
 * @param img the image
 * @return an array of [artifact, value] pairs, or nil without a block
 */
VALUE
rm_get_optional_arguments(VALUE img)
{
    VALUE optional_method_arguments;
    VALUE opt_args;
    VALUE argv[1];

    if (!rb_block_given_p())
    {
        return Qnil;
    }

    optional_method_arguments = rb_const_get_from(Module_Magick, rb_intern("OptionalMethodArguments"));
    argv[0] = img;
    opt_args = rb_class_new_instance(1, argv, optional_method_arguments);

    rb_yield(opt_args);

    VALUE pairs = rb_funcall(rb_iv_get(opt_args, "@artifacts"), rb_intern("to_a"), 0);
    Check_Type(pairs, T_ARRAY);
    VALUE artifacts = rb_ary_new2(RARRAY_LEN(pairs));
    for (long i = 0; i < RARRAY_LEN(pairs); i++)
    {
        VALUE pair = rb_ary_entry(pairs, i);
        Check_Type(pair, T_ARRAY);
        VALUE key = rb_ary_entry(pair, 0);
        VALUE value = rb_ary_entry(pair, 1);

        Check_Type(key, T_STRING);
        key = rb_str_new_frozen(key);
        StringValueCStr(key);
        if (!NIL_P(value))
        {
            Check_Type(value, T_STRING);
            value = rb_str_new_frozen(value);
            StringValueCStr(value);
        }
        rb_ary_push(artifacts, rb_assoc_new(key, value));
    }

    RB_GC_GUARD(optional_method_arguments);
    RB_GC_GUARD(pairs);

    return artifacts;
}


/**
 * Set the artifacts that rm_get_optional_arguments collected on an image.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param artifacts the result of rm_get_optional_arguments
 * @return MagickFalse if ImageMagick could not set an artifact
 */
MagickBooleanType
rm_set_optional_arguments(Image *image, VALUE artifacts)
{
    if (NIL_P(artifacts))
    {
        return MagickTrue;
    }

    for (long i = 0; i < RARRAY_LEN(artifacts); i++)
    {
        VALUE pair = rb_ary_entry(artifacts, i);
        VALUE key = rb_ary_entry(pair, 0);
        VALUE value = rb_ary_entry(pair, 1);

        if (NIL_P(value))
        {
            DeleteImageArtifact(image, RSTRING_PTR(key));
        }
        else if (!SetImageArtifact(image, RSTRING_PTR(key), RSTRING_PTR(value)))
        {
            return MagickFalse;
        }
    }
    return MagickTrue;
}


/**
 * Give the result of a method the values that the source image has for the
 * artifacts that rm_get_optional_arguments collected, so that the options of
 * the block apply only to the call.
 *
 * No Ruby usage (internal function)
 *
 * @param result the image that the method returns
 * @param source the image that the method was called on
 * @param artifacts the result of rm_get_optional_arguments
 * @return MagickFalse if ImageMagick could not set an artifact
 */
MagickBooleanType
rm_restore_optional_arguments(Image *result, Image *source, VALUE artifacts)
{
    if (NIL_P(artifacts))
    {
        return MagickTrue;
    }

    for (long i = 0; i < RARRAY_LEN(artifacts); i++)
    {
        const char *key = RSTRING_PTR(rb_ary_entry(rb_ary_entry(artifacts, i), 0));
        const char *value = GetImageArtifact(source, key);

        if (!value)
        {
            DeleteImageArtifact(result, key);
        }
        else if (!SetImageArtifact(result, key, value))
        {
            return MagickFalse;
        }
    }
    return MagickTrue;
}


/**
 * Copy image options from the Info structure to the Image structure.
 *
 * No Ruby usage (internal function)
 *
 * @param image the Image structure to modify
 * @param info the Info structure
 */
static void copy_options(Image *image, Info *info)
{
    const char *option;

    ResetImageOptionIterator(info);
    for (option = GetNextImageOption(info); option; option = GetNextImageOption(info))
    {
        const char *value;

        value = GetImageOption(info, option);
        if (value)
        {
            set_option_artifact(image, option, value);
        }
    }
}


/**
 * Propagate ImageInfo values to the Image
 *
 * No Ruby usage (internal function)
 *
 * @param image the Image structure to modify
 * @param info the Info structure
 * @param owner the Image object that holds image, an Array of the Image objects
 *   whose images are linked with it, or nil
 * @see SyncImageSettings in mogrify.c in ImageMagick
 */
void rm_sync_image_options(Image *image, Info *info, VALUE owner)
{
    MagickStatusType flags;
    GeometryInfo geometry_info;
    const char *option;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    // The option strings will be set only when their attribute values were
    // set in the optional argument block.
    option = GetImageOption(info, "background");
    if (option)
    {
        image->background_color = info->background_color;
    }

    option = GetImageOption(info, "bordercolor");
    if (option)
    {
        image->border_color = info->border_color;
    }

    if (info->colorspace != UndefinedColorspace)
    {
#if defined(IMAGEMAGICK_7)
        exception = AcquireExceptionInfo();
        DECLARE_GVL_CALL(call, TransformImageColorspace, image, info->colorspace, exception);
        call.hold(owner, true).keep_thread().release(exception).run<void>();
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
#else
        DECLARE_GVL_CALL(call, TransformImageColorspace, image, info->colorspace);
        call.hold(owner, true).keep_thread().run<void>();
        rm_check_image_exception(image, RetainOnError);
#endif
    }

    if (info->compression != UndefinedCompression)
    {
        image->compression = info->compression;
    }

    option = GetImageOption(info, "delay");
    if (option)
    {
        image->delay = strtoul(option, NULL, 0);
    }

    if (info->density)
    {
        flags = ParseGeometry(info->density, &geometry_info);
#if defined(IMAGEMAGICK_7)
        image->resolution.x = geometry_info.rho;
        image->resolution.y = geometry_info.sigma;
#else
        image->x_resolution = geometry_info.rho;
        image->y_resolution = geometry_info.sigma;
#endif
        if ((flags & SigmaValue) == 0)
        {
#if defined(IMAGEMAGICK_7)
            image->resolution.y = image->resolution.x;
#else
            image->y_resolution = image->x_resolution;
#endif
        }
    }

    if (info->depth != 0)
    {
        image->depth = info->depth;
    }

    option = GetImageOption(info, "dispose");
    if (option)
    {
        image->dispose = rm_dispose_to_enum(option);
    }

    if (info->extract)
    {
        ParseAbsoluteGeometry(info->extract, &image->extract_info);
    }

    if (info->fuzz != 0.0)
    {
        image->fuzz = info->fuzz;
    }

    option = GetImageOption(info, "gravity");
    if (option)
    {
        image->gravity = rm_gravity_to_enum(option);
    }

    if (info->interlace != NoInterlace)
    {
        image->interlace = info->interlace;
    }

    option = GetImageOption(info, "mattecolor");
    if (option)
    {
        image->matte_color = info->matte_color;
    }

    if (info->orientation != UndefinedOrientation)
    {
        image->orientation = info->orientation;
    }

    if (info->page)
    {
        ParseAbsoluteGeometry(info->page, &image->page);
    }

    if (info->quality != 0UL)
    {
        image->quality = info->quality;
    }

    option = GetImageOption(info, "scene");
    if (option)
    {
        image->scene = info->scene;
    }

    option = GetImageOption(info, "tile-offset");
    if (option)
    {
        ParseAbsoluteGeometry(option, &image->tile_offset);
    }

    option = GetImageOption(info, "transparent");
    if (option)
    {
        image->transparent_color = info->transparent_color;
    }

    if (info->type != UndefinedType)
    {
        image->type = info->type;
    }

    if (info->units != UndefinedResolution)
    {
        if (image->units != info->units)
        {
            switch (image->units)
            {
              case PixelsPerInchResolution:
              {
                if (info->units == PixelsPerCentimeterResolution)
                {
#if defined(IMAGEMAGICK_7)
                    image->resolution.x /= 2.54;
                    image->resolution.y /= 2.54;
#else
                    image->x_resolution /= 2.54;
                    image->y_resolution /= 2.54;
#endif
                }
                break;
              }
              case PixelsPerCentimeterResolution:
              {
                if (info->units == PixelsPerInchResolution)
                {
#if defined(IMAGEMAGICK_7)
                    image->resolution.x *= 2.54;
                    image->resolution.y *= 2.54;
#else
                    image->x_resolution *= 2.54;
                    image->y_resolution *= 2.54;
#endif
                }
                break;
              }
              default:
                break;
            }
        }

        image->units = info->units;
    }

    copy_options(image, info);

#if defined(IMAGEMAGICK_7)
    // The value of info->compression is referenced when saving the image in ImageMagick 7.
    info->compression = image->compression;
#endif
}


/**
 * Replicate old (ImageMagick < 6.3.2) EXIF:* functionality using
 * GetImageProperty by returning the exif entries as a single string, separated
 * by \n's.  Do this so that RMagick works no matter which version of
 * ImageMagick is in use.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return string representation of exif properties
 * @see magick/identify.c in ImageMagick
 */
VALUE
rm_exif_by_entry(Image *image)
{
    const char *property, *value;
    char *str;
    size_t len = 0, property_l, value_l;
    VALUE v;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();
    GetImageProperty(image, "exif:*", exception);
    CHECK_EXCEPTION();
#else
    GetImageProperty(image, "exif:*");
#endif

    ResetImagePropertyIterator(image);
    property = GetNextImageProperty(image);

    // Measure the exif properties and values
    while (property)
    {
        // ignore properties that don't start with "exif:"
        property_l = rm_strnlen_s(property, MaxTextExtent);
        if (property_l > 5 && rm_strncasecmp(property, "exif:", 5) == 0)
        {
            if (len > 0)
            {
                len += 1;   // there will be a \n between property=value entries
            }
            len += property_l - 5;
#if defined(IMAGEMAGICK_7)
            value = GetImageProperty(image, property, exception);
            CHECK_EXCEPTION();
#else
            value = GetImageProperty(image, property);
#endif
            if (value)
            {
                // add 1 for the = between property and value
                len += 1 + rm_strnlen_s(value, MaxTextExtent);
            }
        }
        property = GetNextImageProperty(image);
    }

    if (len == 0)
    {
#if defined(IMAGEMAGICK_7)
        DestroyExceptionInfo(exception);
#endif
        return Qnil;
    }

    str = (char *)xmalloc(len);
    len = 0;

    // Copy the exif properties and values into the string.
    ResetImagePropertyIterator(image);
    property = GetNextImageProperty(image);

    while (property)
    {
        property_l = rm_strnlen_s(property, MaxTextExtent);
        if (property_l > 5 && rm_strncasecmp(property, "exif:", 5) == 0)
        {
            if (len > 0)
            {
                str[len++] = '\n';
            }
            memcpy(str+len, property+5, property_l-5);
            len += property_l - 5;
#if defined(IMAGEMAGICK_7)
            value = GetImageProperty(image, property, exception);
            if (rm_should_raise_exception(exception, RetainExceptionRetention))
            {
                xfree(str);
                rm_raise_exception(exception);
            }
#else
            value = GetImageProperty(image, property);
#endif
            if (value)
            {
                value_l = rm_strnlen_s(value, MaxTextExtent);
                str[len++] = '=';
                memcpy(str+len, value, value_l);
                len += value_l;
            }
        }
        property = GetNextImageProperty(image);
    }

#if defined(IMAGEMAGICK_7)
    DestroyExceptionInfo(exception);
#endif

    v = rb_str_new(str, len);
    xfree(str);

    RB_GC_GUARD(v);

    return v;
}


/**
 * Replicate old (ImageMagick < 6.3.2) EXIF:! functionality using
 * GetImageProperty by returning the exif entries as a single string, separated
 * by \n's. Do this so that RMagick works no matter which version of
 * ImageMagick is in use.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return string representation of exif properties
 * @see magick/identify.c in ImageMagick
 */
VALUE
rm_exif_by_number(Image *image)
{
    const char *property, *value;
    char *str;
    size_t len = 0, property_l, value_l;
    VALUE v;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();
    GetImageProperty(image, "exif:!", exception);
    CHECK_EXCEPTION();
#else
    GetImageProperty(image, "exif:!");
#endif
    ResetImagePropertyIterator(image);
    property = GetNextImageProperty(image);

    // Measure the exif properties and values
    while (property)
    {
        // ignore properties that don't start with "#"
        property_l = rm_strnlen_s(property, MaxTextExtent);
        if (property_l > 1 && property[0] == '#')
        {
            if (len > 0)
            {
                len += 1;   // there will be a \n between property=value entries
            }
            len += property_l;
#if defined(IMAGEMAGICK_7)
            value = GetImageProperty(image, property, exception);
            CHECK_EXCEPTION();
#else
            value = GetImageProperty(image, property);
#endif
            if (value)
            {
                // add 1 for the = between property and value
                len += 1 + rm_strnlen_s(value, MaxTextExtent);
            }
        }
        property = GetNextImageProperty(image);
    }

    if (len == 0)
    {
#if defined(IMAGEMAGICK_7)
        DestroyExceptionInfo(exception);
#endif
        return Qnil;
    }

    str = (char *)xmalloc(len);
    len = 0;

    // Copy the exif properties and values into the string.
    ResetImagePropertyIterator(image);
    property = GetNextImageProperty(image);

    while (property)
    {
        property_l = rm_strnlen_s(property, MaxTextExtent);
        if (property_l > 1 && property[0] == '#')
        {
            if (len > 0)
            {
                str[len++] = '\n';
            }
            memcpy(str+len, property, property_l);
            len += property_l;
#if defined(IMAGEMAGICK_7)
            value = GetImageProperty(image, property, exception);
            if (rm_should_raise_exception(exception, RetainExceptionRetention))
            {
                xfree(str);
                rm_raise_exception(exception);
            }
#else
            value = GetImageProperty(image, property);
#endif
            if (value)
            {
                value_l = rm_strnlen_s(value, MaxTextExtent);
                str[len++] = '=';
                memcpy(str+len, value, value_l);
                len += value_l;
            }
        }
        property = GetNextImageProperty(image);
    }

#if defined(IMAGEMAGICK_7)
    DestroyExceptionInfo(exception);
#endif

    v = rb_str_new(str, len);
    xfree(str);

    RB_GC_GUARD(v);

    return v;
}


/**
 * Clone an image, handle errors.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Don't trace creation - the clone may not be used as an Image object. Let
 *     the caller do the trace if desired.
 *
 * @param image the image to clone
 * @param owner the Image object that holds image, an Array of the Image objects
 *   whose images are linked with it, or nil
 * @param held another object that the caller uses after the clone, such as an
 *   Image or the Montage options, an Array of them, or nil
 * @param changes whether the caller changes the images of owner after the clone
 * @return the cloned image
 */
Image *
rm_clone_image(Image *image, VALUE owner, VALUE held, bool changes)
{
    Image *clone;
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, CloneImage, image, 0, 0, MagickTrue, exception);
    clone = call.hold(owner, changes).hold(held).keep_thread().release(exception).run<Image *>();
    rm_check_exception(exception, clone, DestroyOnError);
    DestroyExceptionInfo(exception);
    if (!clone)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
#if defined(IMAGEMAGICK_6)
    ClearMagickException(&clone->exception);
#endif

    return clone;
}


/**
 * Remove the ImageMagick links between images in a scene sequence.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - The images remain grouped via the ImageList
 *
 * @param image the image
 */
void
rm_split(Image *image)
{

    if (!image)
    {
        rb_bug("RMagick FATAL: split called with NULL argument.");
    }
    while (image)
    {
        RemoveFirstImageFromList(&image);
    }
}


/**
 * Keep the first image of a list and destroy the others, such as the layers
 * that ImageMagick reads from a PSD file.
 *
 * No Ruby usage (internal function)
 *
 * @param images the list, or NULL
 * @return the first image, or NULL
 */
Image *
rm_first_image(Image *images)
{
    Image *image = RemoveFirstImageFromList(&images);

    DestroyImageList(images);
    return image;
}


#if defined(IMAGEMAGICK_6)
/**
 * If an ExceptionInfo struct in a list of images indicates a warning, issue a
 * warning message. If an ExceptionInfo struct indicates an error, raise an
 * exception and optionally destroy the images.
 *
 * No Ruby usage (internal function)
 *
 * @param imglist the list of images
 * @param retention retention strategy in case of an error (either RetainOnError
 * or DestroyOnError)
 */
void
rm_check_image_exception(Image *imglist, ErrorRetention retention)
{
    ExceptionInfo *exception;
    Image *badboy = NULL;
    Image *image;

    if (imglist == NULL)
    {
        return;
    }

    exception = AcquireExceptionInfo();

    // Find the image with the highest severity
    image = GetFirstImageInList(imglist);
    while (image)
    {
        if (image->exception.severity != UndefinedException)
        {
            if (!badboy || image->exception.severity > badboy->exception.severity)
            {
                badboy = image;
                InheritException(exception, &badboy->exception);
            }

            ClearMagickException(&image->exception);
        }
        image = GetNextImageInList(image);
    }

    if (badboy)
    {
        rm_check_exception(exception, imglist, retention);
    }

    DestroyExceptionInfo(exception);
}
#endif


// The parts of an exception message, formatted as "%s%s%s".
struct ExceptionMessage
{
    const char *reason;
    const char *separator;
    const char *description;
};


/**
 * Get the localized parts of an exception message.
 *
 * No Ruby usage (internal function)
 *
 * @param severity information about the severity of the exception
 * @param reason the reason for the exception, or NULL
 * @param description description of the exception, or NULL
 * @param fallback the text to use when there is neither a reason nor a description
 * @return the reason, the separator and the description, empty strings for the
 *   latter two when there is no description
 */
static ExceptionMessage
localize_exception(const ExceptionType severity, const char *reason, const char *description,
                   const char *fallback)
{
    ExceptionMessage message;

    // A call that fails without setting an exception leaves no reason, and
    // GetLocaleExceptionMessage asserts that it gets one.
    if (!reason)
    {
        reason = description;
        description = NULL;
    }
    message.reason = reason ? GetLocaleExceptionMessage(severity, reason) : fallback;
    message.separator = description ? ": " : "";
    message.description = description ? GetLocaleExceptionMessage(severity, description) : "";
    return message;
}


#define ERROR_MSG_SIZE 1024
/**
 * Formats the exception into the message buffer
 *
 * No Ruby usage (internal function)
 *
 * @param severity information about the severity of the error
 * @param reason the reason for the error, or NULL
 * @param description description of the error, or NULL
 * @param msg the buffer where the exception message should be formatted in
 */
static void
format_exception(const ExceptionType severity, const char *reason, const char *description, char *msg)
{
    ExceptionMessage message = localize_exception(severity, reason, description,
                                                  "ImageMagick failed with no explanation");

    memset(msg, 0, ERROR_MSG_SIZE);
    snprintf(msg, ERROR_MSG_SIZE, "%s%s%s", message.reason, message.separator, message.description);
}


/**
 * Call handle_exception if there is an exception to handle.
 *
 * No Ruby usage (internal function)
 *
 * @param exception information about the exception
 * @param imglist the images that caused the exception
 * @param retention retention strategy in case of an error (either RetainOnError
 * or DestroyOnError)
 */
void
rm_check_exception(ExceptionInfo *exception, Image *imglist, ErrorRetention retention)
{
    if (exception->severity == UndefinedException)
    {
        return;
    }

    handle_exception(exception, imglist, retention);
}



/**
 * Called from ImageMagick for a warning.
 *
 * No Ruby usage (internal function)
 *
 * @param severity information about the severity of the warning
 * @param reason the reason for the warning, or NULL
 * @param description description of the warning, or NULL
 */
void
rm_warning_handler(const ExceptionType severity, const char *reason, const char *description)
{
    ExceptionMessage message = localize_exception(severity, reason, description,
                                                  "ImageMagick gave a warning with no explanation");

    rb_warning("RMagick: %s%s%s", message.reason, message.separator, message.description);
}


/**
 * Called from ImageMagick for an error.
 *
 * No Ruby usage (internal function)
 *
 * @param severity information about the severity of the error
 * @param reason the reason for the error, or NULL
 * @param description description of the error, or NULL
 */
void
rm_error_handler(const ExceptionType severity, const char *reason, const char *description)
{
    char msg[ERROR_MSG_SIZE];

    format_exception(severity, reason, description, msg);

    rm_magick_error(msg);
}


/**
 * Called from ImageMagick for a fatal error.
 *
 * No Ruby usage (internal function)
 *
 * @param severity information about the severity of the error
 * @param reason the reason for the error, or NULL
 * @param description description of the error, or NULL
 * @throw FatalImageMagickError
 */
void
rm_fatal_error_handler(const ExceptionType severity, const char *reason, const char *description)
{
    ExceptionMessage message = localize_exception(severity, reason, description,
                                                  "ImageMagick failed with no explanation");

    rb_raise(Class_FatalImageMagickError, "%s%s%s", message.reason, message.separator, message.description);
}


/**
 * Called when rm_check_exception determines that we need to either issue a
 * warning message or raise an exception. This function allocates a bunch of
 * stack so we don't call it unless we have to.
 *
 * No Ruby usage (internal function)
 *
 * @param exception information about the exception
 * @param imglist the images that caused the exception
 * @param retention retention strategy in case of an error (either RetainOnError
 * or DestroyOnError)
 */
static void
handle_exception(ExceptionInfo *exception, Image *imglist, ErrorRetention retention)
{
    char msg[ERROR_MSG_SIZE];

    // Handle simple warning
    if (exception->severity < ErrorException)
    {
        rm_warning_handler(exception->severity, exception->reason, exception->description);

        // Caller deletes ExceptionInfo...

        return;
    }

    // Raise an exception. We're not coming back...


    // Newly-created images should be destroyed, images that are part
    // of image objects should be retained but split.
    if (imglist)
    {
        if (retention == DestroyOnError)
        {
            DestroyImageList(imglist);
            imglist = NULL;
        }
        else
        {
            rm_split(imglist);
        }
    }

    format_exception(exception->severity, exception->reason, exception->description, msg);

    DestroyExceptionInfo(exception);

    rm_magick_error(msg);
}


/**
 * RMagick expected a result. If it got NULL instead raise an exception.
 *
 * No Ruby usage (internal function)
 *
 * @param image the expected result
 * @throw RuntimeError
 */
void
rm_ensure_result(Image *image)
{
    if (!image)
    {
        rb_raise(rb_eRuntimeError, MagickPackageName " library function failed to return a result.");
    }
}


/**
 * Checks if an error should be raised for the exception.
 *
 * No Ruby usage (internal function)
 *
 * @param exception information about the exception
 * @param retention retention strategy for the exception in case there was no error
 */
MagickBooleanType
rm_should_raise_exception(ExceptionInfo *exception, const ExceptionRetention retention)
{
    if (exception->severity < ErrorException)
    {
        if (exception->severity != UndefinedException)
        {
            rm_warning_handler(exception->severity, exception->reason, exception->description);
        }

        if (retention == DestroyExceptionRetention)
        {
            DestroyExceptionInfo(exception);
        }

        return MagickFalse;
    }

    return MagickTrue;
}


/**
 * Raises an exception.
 *
 * No Ruby usage (internal function)
 *
 * @param exception information about the exception
 */
void
rm_raise_exception(ExceptionInfo *exception)
{
    char msg[ERROR_MSG_SIZE];

    format_exception(exception->severity, exception->reason, exception->description, msg);

    DestroyExceptionInfo(exception);

    rm_magick_error(msg);
}

/**
 * Get IO path.
 *
 * No Ruby usage (internal function)
 *
 * @param io An IO object
 * @return string of the path
 */
VALUE
rm_io_path(VALUE io)
{
#ifdef HAVE_RB_IO_PATH
    return rb_io_path(io);
#else
    rb_io_t *fptr;
    GetOpenFile(io, fptr);
    return fptr->pathv;
#endif
}
