/**
 * Image class methods.
 *
 * Copyright (c) 2002 - 2009 Timothy P. Hunter
 * Copyright (c) 2009 -      Benjamin Thomas and Omer Bar-or
 * Copyright (c) 2009 -      RMagick contributors
 *
 * @file     rmimage.cpp
 * @author   Tim Hunter
 */

#include "rmagick.h"
#include <signal.h>
#include <cfloat>
#include <climits>
#include <cmath>

#define BEGIN_CHANNEL_MASK(image, channels) \
  { \
    ChannelType channel_mask = SetPixelChannelMask(image, (ChannelType)channels);

#define END_CHANNEL_MASK(image) \
    SetPixelChannelMask(image, channel_mask); \
  }

#define CHANGE_RESULT_CHANNEL_MASK(result) \
    if (result != (Image *)NULL) \
      SetPixelChannelMask(result, channel_mask);

#define BEGIN_CHANNEL_CLONE(clone, image, channels) \
    BEGIN_CHANNEL_CLONE_RELEASING(clone, image, channels, NULL, NULL)

#define BEGIN_CHANNEL_CLONE_RELEASING(clone, image, channels, release, ptr) \
  { \
    Image *clone = shallow_clone(image, exception, release, ptr); \
    ChannelType channel_mask = SetPixelChannelMask(clone, (ChannelType)channels);

#define END_CHANNEL_CLONE(clone) \
    DestroyImage(clone); \
  }

#ifndef magick_module
    #define magick_module module
#endif

static VALUE cropper(int, int, VALUE *, VALUE);
static VALUE effect_image(VALUE, int, VALUE *, gvl_function_t);
static VALUE flipflop(int, VALUE, gvl_function_t);
static VALUE rd_image(VALUE, VALUE, gvl_function_t);
static VALUE rotate(int, int, VALUE *, VALUE);
static VALUE scale(int, int, VALUE *, VALUE, gvl_function_t);
static VALUE threshold_image(int, VALUE *, VALUE, gvl_function_t);
static VALUE xform_image(int, VALUE, VALUE, VALUE, VALUE, VALUE, gvl_function_t);
static void replace_image(VALUE, Image *);
static void own_pixel_cache(Image *);
#if defined(IMAGEMAGICK_7)
static void set_pixel_mask(VALUE, PixelMask, VALUE, const Image *, Image *);
#endif
static void delete_fx_properties(Image *);
static VALUE array_from_images(Image *);
static VALUE array_from_synced_images(Image *, Info *);
static VALUE file_arg_rescue(VALUE, VALUE ATTRIBUTE_UNUSED) ATTRIBUTE_NORETURN;
static void rm_image_free(void *ptr);
static size_t rm_image_memsize(const void *ptr);
static size_t pixel_buffer_count(size_t, size_t, size_t);
static void check_pixel_geometry(const Image *, long, long, long, long);
static void color_to_image_pixel(ColorspaceType, Pixel *, VALUE);
static PixelColor image_border_color(const Image *);
static void border_color_to_colorspace(const Image *, Pixel *, ColorspaceType);
static VALUE colormap_color_name(Image *, const PixelColor *);
static void pixel_to_colormap_color(Image *, PixelColor *, const Pixel *);
static Image *color_to_magickpixel(VALUE, MagickPixel *, VALUE);
#if defined(IMAGEMAGICK_7)
static void get_pixel_color(const Image *, const Quantum *, PixelColor *);
#else
static bool index_is_black(const Image *);
static VALUE pixel_from_packet(const PixelPacket *, IndexPacket);
static void cmyk_pixel_to_rgb(const Pixel *, PixelColor *);
#endif

const rb_data_type_t rm_image_data_type = {
    "Magick::Image",
    { NULL, rm_image_free, rm_image_memsize, },
    0, 0,
    RUBY_TYPED_FROZEN_SHAREABLE | RM_TYPED_FREE_IMMEDIATELY,
};

static const char *BlackPointCompensationKey = "PROFILE:black-point-compensation";


DEFINE_GVL_STUB4(AdaptiveBlurImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(AdaptiveResizeImage, const Image *, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB4(AdaptiveSharpenImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(AdaptiveThresholdImage, const Image *, const size_t, const size_t, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(AffineTransformImage, const Image *, const AffineMatrix *, ExceptionInfo *);
DEFINE_GVL_STUB2(Base64Decode, const char *, size_t *);
DEFINE_GVL_STUB4(BlobToImage, const ImageInfo *, const void *, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB3(BlueShiftImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(BlurImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(CharcoalImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(ChopImage, const Image *, const RectangleInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(ColorMatrixImage, const Image *, const KernelInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(CropImage, const Image *, const RectangleInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(DecipherImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB2(DespeckleImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB6(DistortImage, const Image *, DistortMethod, const size_t, const double *, MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB3(EdgeImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(EmbossImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(EncipherImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB2(EnhanceImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(ExcerptImage, const Image *, const RectangleInfo *, ExceptionInfo *);
DEFINE_GVL_STUB9(ExportImagePixels, const Image *, const ssize_t, const ssize_t, const size_t, const size_t, const char *, const StorageType, void *, ExceptionInfo *);
DEFINE_GVL_STUB3(ExtentImage, const Image *, const RectangleInfo *, ExceptionInfo *);
DEFINE_GVL_STUB2(FlipImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(FlopImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(GaussianBlurImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB6(GetAuthenticPixels, Image *, const ssize_t, const ssize_t, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB2(GetImageDepth, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(GetImageHistogram, const Image *, size_t *, ExceptionInfo *);
DEFINE_GVL_STUB3(GetNumberColors, const Image *, FILE *, ExceptionInfo *);
DEFINE_GVL_STUB6(GetVirtualPixels, const Image *, const ssize_t, const ssize_t, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB4(ImageToBlob, const ImageInfo *, Image *, size_t *, ExceptionInfo *);
DEFINE_GVL_STUB2(MagnifyImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(MinifyImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(PingImage, const ImageInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(PreviewImage, const Image *, const PreviewType, ExceptionInfo *);
DEFINE_GVL_STUB2(ReadImage, const ImageInfo *, ExceptionInfo *);
DEFINE_GVL_STUB4(RollImage, const Image *, const ssize_t, const ssize_t, ExceptionInfo *);
DEFINE_GVL_STUB3(RotateImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(SampleImage, const Image *, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB4(ScaleImage, const Image *, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB3(SepiaToneImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(ShadeImage, const Image *, const MagickBooleanType, const double, const double,ExceptionInfo *);
DEFINE_GVL_STUB6(ShadowImage, const Image *, const double, const double, const ssize_t, const ssize_t,  ExceptionInfo *);
DEFINE_GVL_STUB4(SharpenImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(ShaveImage, const Image *, const RectangleInfo *, ExceptionInfo *);
DEFINE_GVL_STUB4(ShearImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(SketchImage, const Image *, const double, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(SpliceImage, const Image *, const RectangleInfo *, ExceptionInfo *);
DEFINE_GVL_STUB5(StatisticImage, const Image *, const StatisticType, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB3(SteganoImage, const Image *, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(StereoImage, const Image *, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(SyncAuthenticPixels, Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(ThumbnailImage, const Image *, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB2(TransposeImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(TransverseImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(TrimImage, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(UniqueImageColors, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB6(UnsharpMaskImage, const Image *, const double, const double, const double, const double,  ExceptionInfo *);
DEFINE_GVL_STUB6(VignetteImage, const Image *, const double, const double, const ssize_t, const ssize_t, ExceptionInfo *);
#if defined(IMAGEMAGICK_7)
DEFINE_GVL_STUB4(AddNoiseImage, const Image *, const NoiseType, const double, ExceptionInfo *);
DEFINE_GVL_STUB2(AutoGammaImage, Image *, ExceptionInfo *);
DEFINE_GVL_STUB2(AutoLevelImage, Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(BilevelImage, Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(BlackThresholdImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB4(BorderImage, const Image *, const RectangleInfo *, const CompositeOperator, ExceptionInfo *);
#if defined(MAGICKCORE_HDRI_SUPPORT)
DEFINE_GVL_STUB2(ClampImage, Image *, ExceptionInfo *);
#endif
DEFINE_GVL_STUB5(CloneImage, const Image *, const size_t, const size_t, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB4(ClutImage, Image *, const Image *, const PixelInterpolateMethod, ExceptionInfo *);
DEFINE_GVL_STUB4(ColorizeImage, const Image *, const char *, const PixelInfo *, ExceptionInfo *);
DEFINE_GVL_STUB5(CompareImages, Image *, const Image *, const MetricType, double *, ExceptionInfo *);
DEFINE_GVL_STUB7(CompositeImage, Image *, const Image *, const CompositeOperator, const MagickBooleanType, const ssize_t, const ssize_t, ExceptionInfo *);
DEFINE_GVL_STUB2(CompressImageColormap, Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(ContrastImage, Image *, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB4(ContrastStretchImage, Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(ConvolveImage, const Image *, const KernelInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(CycleColormapImage, Image *, const ssize_t, ExceptionInfo *);
DEFINE_GVL_STUB4(DrawAffineImage, Image *, const Image *, const AffineMatrix *, ExceptionInfo *);
DEFINE_GVL_STUB2(EqualizeImage, Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(EvaluateImage, Image *, const MagickEvaluateOperator, const double, ExceptionInfo *);
DEFINE_GVL_STUB7(FloodfillPaintImage, Image *, const DrawInfo *, const PixelInfo *, const ssize_t, const ssize_t, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB4(FrameImage, const Image *, const FrameInfo *, const CompositeOperator, ExceptionInfo *);
DEFINE_GVL_STUB5(FunctionImage, Image *, const MagickFunction, const size_t, const double *, ExceptionInfo *);
DEFINE_GVL_STUB3(FxImage, const Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB3(GammaImage, Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(GetImageEntropy, const Image *, double *, ExceptionInfo *);
DEFINE_GVL_STUB4(GetImageExtrema, const Image *, size_t *, size_t *, ExceptionInfo *);
DEFINE_GVL_STUB3(GetImageMask, const Image *, const PixelMask, ExceptionInfo *);
DEFINE_GVL_STUB4(GetImageMean, const Image *, double *, double *, ExceptionInfo *);
DEFINE_GVL_STUB4(ImplodeImage, const Image *, const double, const PixelInterpolateMethod, ExceptionInfo *);
DEFINE_GVL_STUB9(ImportImagePixels, Image *, const ssize_t, const ssize_t, const size_t, const size_t, const char *, const StorageType, const void *, ExceptionInfo *);
DEFINE_GVL_STUB5(IsEquivalentImage, const Image *, const Image *, ssize_t *, ssize_t *, ExceptionInfo *);
DEFINE_GVL_STUB5(LevelImage, Image *, const double, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(LevelImageColors, Image *, const PixelInfo *, const PixelInfo *, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB5(LevelizeImage, Image *, const double, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(LinearStretchImage, Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(ModulateImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB5(MorphologyImage, const Image *, const MorphologyMethod, const ssize_t, const KernelInfo *, ExceptionInfo *);
DEFINE_GVL_STUB5(MotionBlurImage, const Image *, const double, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(NegateImage, Image *, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB2(NormalizeImage, Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(OilPaintImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(OpaquePaintImage, Image *, const PixelInfo *, const PixelInfo *, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB3(OrderedDitherImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB6(PolaroidImage, const Image *, const DrawInfo *, const char *, const double, const PixelInterpolateMethod, ExceptionInfo *);
DEFINE_GVL_STUB4(PosterizeImage, Image *, const size_t, const DitherMethod, ExceptionInfo *);
DEFINE_GVL_STUB5(ProfileImage, Image *, const char *, const void *, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB3(QuantizeImage, const QuantizeInfo *, Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(RaiseImage, Image *, const RectangleInfo *, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB4(RandomThresholdImage, Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(RemapImage, const QuantizeInfo *, Image *, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB5(ResampleImage, const Image *, const double, const double, const FilterType, ExceptionInfo *);
DEFINE_GVL_STUB2(ResetImagePixels, Image *, ExceptionInfo *);
DEFINE_GVL_STUB5(ResizeImage, const Image *, const size_t, const size_t, const FilterType, ExceptionInfo *);
DEFINE_GVL_STUB3(RotationalBlurImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB6(SegmentImage, Image *, const ColorspaceType, const MagickBooleanType, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(SelectiveBlurImage, const Image *, const double, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(SeparateImage, const Image *, const ChannelType, ExceptionInfo *);
DEFINE_GVL_STUB2(SeparateImages, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(SetImageAlphaChannel, Image *, const AlphaChannelOption, ExceptionInfo *);
DEFINE_GVL_STUB2(SetImageBackgroundColor, Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(SetImageDepth, Image *, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB4(SetImageExtent, Image *, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB4(SetImageMask, Image *, const PixelMask, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(SetImageStorageClass, Image *, const ClassType, ExceptionInfo *);
DEFINE_GVL_STUB5(SigmoidalContrastImage, Image *, const MagickBooleanType, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB2(SignatureImage, Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(SolarizeImage, Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(SparseColorImage, const Image *, const SparseColorMethod, const size_t, const double *, ExceptionInfo *);
DEFINE_GVL_STUB4(SpreadImage, const Image *, const PixelInterpolateMethod, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(SwirlImage, const Image *, double, const PixelInterpolateMethod, ExceptionInfo *);
DEFINE_GVL_STUB2(SyncImage, Image *, ExceptionInfo *);
DEFINE_GVL_STUB4(TintImage, const Image *, const char *, const PixelInfo *, ExceptionInfo *);
DEFINE_GVL_STUB3(TransformImageColorspace, Image *, const ColorspaceType, ExceptionInfo *);
DEFINE_GVL_STUB5(TransparentPaintImage, Image *, const PixelInfo *, const Quantum, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB6(TransparentPaintImageChroma, Image *, const PixelInfo *, const PixelInfo *, const Quantum, const MagickBooleanType, ExceptionInfo *);
DEFINE_GVL_STUB5(WaveImage, const Image *, const double, const double, const PixelInterpolateMethod, ExceptionInfo *);
DEFINE_GVL_STUB3(WhiteThresholdImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB3(WriteImage, const ImageInfo *, Image *, ExceptionInfo *);
#else
DEFINE_GVL_STUB5(AdaptiveBlurImageChannel, const Image *, const ChannelType, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(AdaptiveSharpenImageChannel, const Image *, const ChannelType, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(AddNoiseImage, const Image *, const NoiseType, ExceptionInfo *);
DEFINE_GVL_STUB4(AddNoiseImageChannel, const Image *, const ChannelType, const NoiseType, ExceptionInfo *);
DEFINE_GVL_STUB2(AutoGammaImageChannel, Image *, const ChannelType);
DEFINE_GVL_STUB2(AutoLevelImageChannel,Image *, const ChannelType);
DEFINE_GVL_STUB3(BilevelImageChannel, Image *, const ChannelType,const double);
DEFINE_GVL_STUB2(BlackThresholdImage, Image *, const char *);
DEFINE_GVL_STUB5(BlurImageChannel, const Image *, const ChannelType, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(BorderImage, const Image *, const RectangleInfo *, ExceptionInfo *);
#if defined(MAGICKCORE_HDRI_SUPPORT)
DEFINE_GVL_STUB2(ClampImageChannel, Image *, const ChannelType);
#endif
DEFINE_GVL_STUB3(ClutImageChannel, Image *, const ChannelType, const Image *);
DEFINE_GVL_STUB4(ColorizeImage, const Image *, const char *, const PixelPacket, ExceptionInfo *);
DEFINE_GVL_STUB6(CompareImageChannels, Image *, const Image *, const ChannelType, const MetricType, double *, ExceptionInfo *);
DEFINE_GVL_STUB5(CompositeImage, Image *, const CompositeOperator, const Image *, const ssize_t, const ssize_t);
DEFINE_GVL_STUB6(CompositeImageChannel, Image *, const ChannelType, const CompositeOperator, const Image *, const ssize_t, const ssize_t);
DEFINE_GVL_STUB1(CompressImageColormap, Image *);
DEFINE_GVL_STUB2(ContrastImage, Image *, const MagickBooleanType);
DEFINE_GVL_STUB4(ContrastStretchImageChannel, Image *, const ChannelType, const double, const double);
DEFINE_GVL_STUB4(ConvolveImage, const Image *, const size_t, const double *, ExceptionInfo *);
DEFINE_GVL_STUB5(ConvolveImageChannel, const Image *, const ChannelType, const size_t, const double *, ExceptionInfo *);
DEFINE_GVL_STUB2(CycleColormapImage, Image *, const ssize_t);
DEFINE_GVL_STUB3(DrawAffineImage, Image *, const Image *, const AffineMatrix *);
DEFINE_GVL_STUB1(EqualizeImage, Image *);
DEFINE_GVL_STUB2(EqualizeImageChannel, Image *, const ChannelType);
DEFINE_GVL_STUB5(EvaluateImageChannel, Image *, const ChannelType, const MagickEvaluateOperator, const double, ExceptionInfo *);
DEFINE_GVL_STUB7(FloodfillPaintImage, Image *, const ChannelType, const DrawInfo *, const MagickPixelPacket *, const ssize_t, const ssize_t, const MagickBooleanType);
DEFINE_GVL_STUB3(FrameImage, const Image *, const FrameInfo *, ExceptionInfo *);
DEFINE_GVL_STUB6(FunctionImageChannel, Image *, const ChannelType, const MagickFunction, const size_t, const double *, ExceptionInfo *);
DEFINE_GVL_STUB4(FxImageChannel, const Image *, const ChannelType, const char *, ExceptionInfo *);
DEFINE_GVL_STUB3(GammaImageChannel, Image *, const ChannelType, const double);
DEFINE_GVL_STUB5(GaussianBlurImageChannel, const Image *, const ChannelType, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(GetImageChannelDepth, const Image *, const ChannelType, ExceptionInfo *);
DEFINE_GVL_STUB6(GetImageChannelDistortion, Image *, const Image *, const ChannelType, const MetricType, double *, ExceptionInfo *);
DEFINE_GVL_STUB4(GetImageChannelEntropy, const Image *, const ChannelType, double *, ExceptionInfo *);
DEFINE_GVL_STUB5(GetImageChannelExtrema, const Image *, const ChannelType, size_t *, size_t *, ExceptionInfo *);
DEFINE_GVL_STUB5(GetImageChannelMean, const Image *, const ChannelType, double *, double *, ExceptionInfo *);
DEFINE_GVL_STUB2(GetImageClipMask, const Image *, ExceptionInfo *);
DEFINE_GVL_STUB3(ImplodeImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB8(ImportImagePixels, Image *, const ssize_t, const ssize_t, const size_t,const size_t,const char *, const StorageType, const void *);
DEFINE_GVL_STUB5(IsImageSimilar, const Image *, const Image *, ssize_t *, ssize_t *, ExceptionInfo *);
DEFINE_GVL_STUB5(LevelColorsImageChannel, Image *, const ChannelType, const MagickPixelPacket *, const MagickPixelPacket *, const MagickBooleanType);
DEFINE_GVL_STUB2(LevelImage, Image *, const char *);
DEFINE_GVL_STUB5(LevelImageChannel, Image *, const ChannelType, const double, const double, const double);
DEFINE_GVL_STUB5(LevelizeImageChannel, Image *, const ChannelType, const double, const double, const double);
DEFINE_GVL_STUB3(LinearStretchImage, Image *, const double, const double);
DEFINE_GVL_STUB2(ModulateImage, Image *, const char *);
DEFINE_GVL_STUB6(MorphologyImageChannel, const Image *, const ChannelType, const MorphologyMethod, const ssize_t, const KernelInfo *, ExceptionInfo *);
DEFINE_GVL_STUB2(NegateImage, Image *, const MagickBooleanType);
DEFINE_GVL_STUB3(NegateImageChannel, Image *, const ChannelType, const MagickBooleanType);
DEFINE_GVL_STUB1(NormalizeImage, Image *);
DEFINE_GVL_STUB2(NormalizeImageChannel, Image *, const ChannelType);
DEFINE_GVL_STUB3(OilPaintImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(OpaquePaintImageChannel, Image *, const ChannelType, const MagickPixelPacket *, const MagickPixelPacket *, const MagickBooleanType);
DEFINE_GVL_STUB3(OrderedPosterizeImage, Image *, const char *, ExceptionInfo *);
DEFINE_GVL_STUB4(PolaroidImage, const Image *, const DrawInfo *, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(PosterizeImage, Image *, const size_t, const MagickBooleanType);
DEFINE_GVL_STUB5(ProfileImage, Image *, const char *, const void *, const size_t, const MagickBooleanType);
DEFINE_GVL_STUB2(QuantizeImage, const QuantizeInfo *, Image *);
DEFINE_GVL_STUB3(RaiseImage, Image *, const RectangleInfo *, const MagickBooleanType);
DEFINE_GVL_STUB4(RandomThresholdImageChannel, Image *, const ChannelType, const char *, ExceptionInfo *);
DEFINE_GVL_STUB3(RemapImage, const QuantizeInfo *, Image *, const Image *);
DEFINE_GVL_STUB6(ResampleImage, const Image *, const double, const double, const FilterTypes, const double, ExceptionInfo *);
#if defined(IMAGEMAGICK_GREATER_THAN_EQUAL_6_9_10)
DEFINE_GVL_STUB2(ResetImagePixels, Image *, ExceptionInfo *);
#endif
DEFINE_GVL_STUB6(ResizeImage, const Image *, const size_t, const size_t, const FilterTypes, const double, ExceptionInfo *);
DEFINE_GVL_STUB5(SegmentImage, Image *, const ColorspaceType, const MagickBooleanType, const double, const double);
DEFINE_GVL_STUB6(SelectiveBlurImageChannel, const Image *, const ChannelType, const double, const double,  const double, ExceptionInfo *);
DEFINE_GVL_STUB2(SeparateImageChannel, Image *, const ChannelType);
DEFINE_GVL_STUB3(SeparateImages, const Image *, const ChannelType, ExceptionInfo *);
DEFINE_GVL_STUB2(SetImageAlphaChannel, Image *, const AlphaChannelType);
DEFINE_GVL_STUB1(SetImageBackgroundColor, Image *);
DEFINE_GVL_STUB3(SetImageChannelDepth, Image *, const ChannelType, const size_t);
DEFINE_GVL_STUB2(SetImageClipMask, Image *, const Image *);
DEFINE_GVL_STUB2(SetImageDepth, Image *, const size_t);
DEFINE_GVL_STUB3(SetImageExtent, Image *, const size_t, const size_t);
DEFINE_GVL_STUB2(SetImageMask, Image *, const Image *);
DEFINE_GVL_STUB2(SetImageStorageClass, Image *, const ClassType);
DEFINE_GVL_STUB5(SharpenImageChannel, const Image *, const ChannelType, const double, const double,  ExceptionInfo *);
DEFINE_GVL_STUB5(SigmoidalContrastImageChannel, Image *, const ChannelType, const MagickBooleanType, const double, const double);
DEFINE_GVL_STUB1(SignatureImage, Image *);
DEFINE_GVL_STUB2(SolarizeImage, Image *, const double);
DEFINE_GVL_STUB6(SparseColorImage, const Image *, const ChannelType, const SparseColorMethod, const size_t, const double *, ExceptionInfo *);
DEFINE_GVL_STUB3(SpreadImage, const Image *, const double, ExceptionInfo *);
DEFINE_GVL_STUB3(SwirlImage, const Image *, double, ExceptionInfo *);
DEFINE_GVL_STUB1(SyncImage, Image *);
DEFINE_GVL_STUB4(TintImage, const Image *, const char *, const PixelPacket, ExceptionInfo *);
DEFINE_GVL_STUB2(TransformImageColorspace, Image *, const ColorspaceType);
DEFINE_GVL_STUB4(TransparentPaintImage, Image *, const MagickPixelPacket *, const Quantum, const MagickBooleanType);
DEFINE_GVL_STUB5(TransparentPaintImageChroma, Image *, const MagickPixelPacket *, const MagickPixelPacket *, const Quantum, const MagickBooleanType);
DEFINE_GVL_STUB7(UnsharpMaskImageChannel, const Image *, const ChannelType, const double, const double,  const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB4(WaveImage, const Image *, const double, const double, ExceptionInfo *);
DEFINE_GVL_STUB2(WhiteThresholdImage, Image *, const char *);
DEFINE_GVL_STUB2(WriteImage, const ImageInfo *, Image *);
#endif

DEFINE_GVL_STUB6(GetCacheViewAuthenticPixels, CacheView *, const ssize_t, const ssize_t, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB6(GetCacheViewVirtualPixels, const CacheView *, const ssize_t, const ssize_t, const size_t, const size_t, ExceptionInfo *);
DEFINE_GVL_STUB2(SyncCacheViewAuthenticPixels, CacheView *, ExceptionInfo *);

// A copy of the image that shares its pixels and blob, for a call to change in
// place of the image, which others may share. If the copy fails, release(ptr)
// frees what the caller allocated before raising.
static Image *
shallow_clone(Image *image, ExceptionInfo *exception, void (*release)(void *) = NULL, void *ptr = NULL)
{
    Image *clone = CloneImage(image, 0, 0, MagickFalse, exception);

    if (!clone || exception->severity >= ErrorException)
    {
        if (release)
        {
            release(ptr);
        }
        if (clone)
        {
            DestroyImage(clone);
        }
        rm_check_exception(exception, NULL, RetainOnError);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    clone->next = NULL;
    clone->previous = NULL;
    return clone;
}


/**
 * Set "compose:args" on the image that a composite draws onto. If that fails,
 * destroy the image and raise.
 *
 * No Ruby usage (internal function)
 *
 * @param dest the image to composite onto, owned by the caller
 * @param args the value of "compose:args"
 */
static void
set_compose_args(Image *dest, const char *args)
{
    if (!SetImageArtifact(dest, "compose:args", args))
    {
        DestroyImage(dest);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
}


/**
 * Give the result of a composite the "compose:args" of the image it was called
 * on back, so that the value set for the call does not stay on the result.
 *
 * No Ruby usage (internal function)
 *
 * @param result the result of the composite
 * @param image the image that the method was called on
 */
static void
restore_compose_args(Image *result, Image *image)
{
    const char *value = GetImageArtifact(image, "compose:args");

    if (!value)
    {
        DeleteImageArtifact(result, "compose:args");
    }
    else if (!SetImageArtifact(result, "compose:args", value))
    {
        DestroyImage(result);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
}


/**
 * Give a result the artifact of the image that a method was called on, or none, instead of the one
 * set for the call. It does not raise, so that the caller can check the exception info after it.
 *
 * No Ruby usage (internal function)
 *
 * @param result the result image
 * @param image the image that the method was called on
 * @param key the name of the artifact
 */
static void
restore_artifact(Image *result, Image *image, const char *key)
{
    const char *value = GetImageArtifact(image, key);

    if (value)
    {
        (void) SetImageArtifact(result, key, value);
    }
    else
    {
        (void) DeleteImageArtifact(result, key);
    }
}

#if defined(IMAGEMAGICK_6)
static void
shallow_clone_release_image(void *image)
{
    DestroyImage((Image *)image);
}


/**
 * Return a copy of the image to composite with "compose:args" set, since older
 * ImageMagick 6 releases read it from that image instead of dest. If that
 * fails, destroy dest and raise.
 *
 * No Ruby usage (internal function)
 *
 * @param dest the image to composite onto, owned by the caller
 * @param source the image to composite
 * @param args the value of "compose:args"
 * @return a copy of source
 */
static Image *
compose_args_source(Image *dest, Image *source, const char *args)
{
    ExceptionInfo *exception = AcquireExceptionInfo();
    Image *clone = shallow_clone(source, exception, shallow_clone_release_image, dest);

    DestroyExceptionInfo(exception);
    if (!SetImageArtifact(clone, "compose:args", args))
    {
        DestroyImage(clone);
        DestroyImage(dest);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    return clone;
}
#endif


/**
 * Set the options of a method's block on the copy of the image that the call
 * uses. If that fails, free the copy and the exception, and raise.
 *
 * No Ruby usage (internal function)
 *
 * @param clone the copy of the image
 * @param artifacts the result of rm_get_optional_arguments
 * @param exception the exception info
 * @param release a function that frees ptr before raising, or NULL
 * @param ptr the memory that release frees
 */
static void
set_optional_arguments(Image *clone, VALUE artifacts, ExceptionInfo *exception, void (*release)(void *) = NULL, void *ptr = NULL)
{
    if (!rm_set_optional_arguments(clone, artifacts))
    {
        DestroyImage(clone);
        if (release)
        {
            release(ptr);
        }
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
}


/**
 * Give the result of a call the artifacts of the image it was called on back,
 * so that the options of the block are not kept on the result. If that fails,
 * free the result and the exception, and raise.
 *
 * No Ruby usage (internal function)
 *
 * @param result the image that the method returns, or NULL
 * @param image the image that the method was called on
 * @param artifacts the result of rm_get_optional_arguments
 * @param exception the exception of the call
 */
static void
restore_optional_arguments(Image *result, Image *image, VALUE artifacts, ExceptionInfo *exception)
{
    if (result && !rm_restore_optional_arguments(result, image, artifacts))
    {
        DestroyImage(result);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
}

// Call a method on a copy of a frozen image, which may be shared with other
// Ractors, and destroy the copy when the method returns.
template <typename... Args>
static VALUE
call_on_copy(VALUE self, Image *(*copy_image)(Image *, VALUE), VALUE (*method)(VALUE, Args...), Args... args)
{
    VALUE copy = rm_image_wrap(copy_image(rm_check_readable(self), self));
    VALUE result = method(copy, args...);
    Image *image = rm_image_get(copy);

    rm_image_set(copy, NULL);
    rm_image_destroy(image);
    return result;
}

// ImageMagick changes the image that it writes, and reads its pixels through
// the default nexus of the pixel cache, so write a copy of a frozen image.
template <typename... Args>
static VALUE
write_copy(VALUE self, VALUE (*write)(VALUE, Args...), Args... args)
{
    return call_on_copy(self, [](Image *image, VALUE owner) { return rm_copy_image(image, owner); }, write, args...);
}

// A copy of an image that shares its pixels, with properties and profiles of
// its own
static Image *
copy_properties(Image *image, VALUE owner ATTRIBUTE_UNUSED)
{
    ExceptionInfo *exception = AcquireExceptionInfo();
    Image *clone = shallow_clone(image, exception);

#if defined(IMAGEMAGICK_6)
    // CloneImage passes on what is left in the exception of the image.
    ClearMagickException(&clone->exception);
#endif
    DestroyExceptionInfo(exception);
    return clone;
}

// GetImageProperty stores in the image what it parses from a profile or
// computes for a key with a colon, and the image keeps the iterators of its
// properties and profiles, so read those of a copy of a frozen image.
template <typename... Args>
static VALUE
read_copy(VALUE self, VALUE (*read)(VALUE, Args...), Args... args)
{
    return call_on_copy(self, copy_properties, read, args...);
}

#if defined(IMAGEMAGICK_7)
static void
destroy_kernel_info(void *ptr)
{
    DestroyKernelInfo((KernelInfo *)ptr);
}
#endif

static void
destroy_cache_view(void *ptr, intptr_t arg ATTRIBUTE_UNUSED)
{
    DestroyCacheView((CacheView *)ptr);
}

static void
check_cache_view_exception(CacheView *view, ExceptionInfo *exception)
{
    if (rm_should_raise_exception(exception, RetainExceptionRetention))
    {
        DestroyCacheView(view);
        rm_raise_exception(exception);
    }
}

// Destroy the KernelInfo of Image#recolor, whose values are Ruby memory
static void
destroy_color_matrix(void *ptr, intptr_t arg ATTRIBUTE_UNUSED)
{
    KernelInfo *kernel_info = (KernelInfo *)ptr;

    xfree((void *)kernel_info->values);
    kernel_info->values = (double *) NULL;
    DestroyKernelInfo(kernel_info);
}

/**
 * Returns the alpha value from the hash.
 *
 * No Ruby usage (internal function)
 *
 * @kwargs the keyword arguments
 */
static Quantum
get_named_alpha_value(VALUE kwargs)
{
    ID keyword_ids[] = { rb_intern("alpha") };
    VALUE alpha;

    rb_get_kwargs(kwargs, keyword_ids, 1, 0, &alpha);
    if (NIL_P(alpha))
    {
        rb_raise(rb_eArgError, "missing keyword: alpha");
    }

    return APP2QUANTUM(alpha);
}


/**
 * Raise ArgumentError unless sigma is a finite number between -1e153 and 1e153.
 *
 * No Ruby usage (internal function)
 *
 * @param sigma the sigma value
 */
static void
check_sigma_range(double sigma)
{
    if (!std::isfinite(sigma))
    {
        rb_raise(rb_eArgError, "sigma must be finite");
    }
    // ImageMagick 6 and 7.1.2-36 or older never finish a 2D kernel width once
    // 2 * pi * sigma^2 overflows (about 5.4e153), and the 1D one crawls from
    // about 4.7e153, where 1 / (2 * sigma^2) falls below DBL_MIN.
    if (fabs(sigma) > 1e153)
    {
        rb_raise(rb_eArgError, "sigma must be between -1e153 and 1e153");
    }
}


/**
 * Raise ArgumentError unless sigma is a finite number other than 0.0 and
 * between -1e153 and 1e153.
 *
 * No Ruby usage (internal function)
 *
 * @param sigma the sigma value
 */
static void
check_sigma(double sigma)
{
    if (sigma == 0.0)
    {
        rb_raise(rb_eArgError, "sigma must be != 0.0");
    }
    check_sigma_range(sigma);
}


// aliases for common use of structure types; AdaptiveBlurImage, AdaptiveSharpenImage
typedef GVL_STRUCT_TYPE(AdaptiveBlurImage) GVL_STRUCT_TYPE(adaptive_method);

/**
 * Call Adaptive(Blur|Sharpen)Image.
 *
 * No Ruby usage (internal function)
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param fp pointer to the function to call
 * @return a new image
 */
static VALUE
adaptive_method(int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    double radius = 0.0;
    double sigma = 1.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 2:
            sigma = NUM2DBL(argv[1]);
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
            break;
    }

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL_FP(call, adaptive_method, fp, image, radius, sigma, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


// aliases for common use of structure types; AdaptiveBlurImage, AdaptiveSharpenImage, AdaptiveBlurImageChannel, AdaptiveSharpenImageChannel
#if defined(IMAGEMAGICK_7)
typedef GVL_STRUCT_TYPE(AdaptiveBlurImage) GVL_STRUCT_TYPE(adaptive_channel_method);
#else
typedef GVL_STRUCT_TYPE(AdaptiveBlurImageChannel) GVL_STRUCT_TYPE(adaptive_channel_method);
#endif

/**
 * Call Adaptive(Blur|Sharpen)ImageChannel.
 *
 * No Ruby usage (internal function)
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param fp pointer to the function to call
 * @return a new image
 */
static VALUE
adaptive_channel_method(int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    double radius = 0.0;
    double sigma = 1.0;
    ExceptionInfo *exception;
    ChannelType channels;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    switch (argc)
    {
        case 2:
            sigma = NUM2DBL(argv[1]);
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            raise_ChannelType_error(argv[argc-1]);
            break;
    }

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL_FP(call, adaptive_channel_method, fp, masked, radius, sigma, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL_FP(call, adaptive_channel_method, fp, image, channels, radius, sigma, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif

    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Adaptively blurs the image by blurring more intensely near image edges and less intensely far
 * from edges. The {Magick::Image#adaptive_blur} method blurs the image with a Gaussian operator of
 * the given radius and standard deviation (sigma). For reasonable results, radius should be larger
 * than sigma. Use a radius of 0 and adaptive_blur selects a suitable radius for you.
 *
 * @overload adaptive_blur(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] The radius of the Gaussian in pixels, not counting the center pixel.
 *   @param sigma [Numeric] The standard deviation of the Laplacian, in pixels.
 *     This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_adaptive_blur(int argc, VALUE *argv, VALUE self)
{
    return adaptive_method(argc, argv, self, GVL_FUNC(AdaptiveBlurImage));
}


/**
 * The same as {Magick::Image#adaptive_blur} except only the specified channels are blurred.
 *
 * @overload adaptive_blur_channel(radius = 0.0, sigma = 1.0, channel = Magick::AllChannels)
 *   @param radius [Numeric] The radius of the Gaussian in pixels, not counting the center pixel.
 *   @param sigma [Numeric] The standard deviation of the Laplacian, in pixels.
 *     This value cannot be 0.0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload adaptive_blur_channel(radius = 0.0, sigma = 1.0, *channels)
 *   @param radius [Numeric] The radius of the Gaussian in pixels, not counting the center pixel.
 *   @param sigma [Numeric] The standard deviation of the Laplacian, in pixels.
 *     This value cannot be 0.0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_adaptive_blur_channel(int argc, VALUE *argv, VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return adaptive_channel_method(argc, argv, self, GVL_FUNC(AdaptiveBlurImage));
#else
    return adaptive_channel_method(argc, argv, self, GVL_FUNC(AdaptiveBlurImageChannel));
#endif
}


/**
 * Resizes the image with data dependent triangulation.
 *
 * @overload adaptive_resize(scale_val)
 *   @param scale_val [Numeric] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver.
 *
 * @overload adaptive_resize(cols, rows)
 *   @param cols [Numeric] The desired column size
 *   @param rows [Numeric] The desired row size.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_adaptive_resize(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    unsigned long rows, columns;
    double scale_val, drows, dcols;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 2:
            rows = NUM2ULONG(argv[1]);
            columns = NUM2ULONG(argv[0]);
            image = rm_check_readable(self);
            break;
        case 1:
            scale_val = NUM2DBL(argv[0]);
            if (scale_val < 0.0)
            {
                rb_raise(rb_eArgError, "invalid scale_val value (%g given)", scale_val);
            }
            image = rm_check_readable(self);
            drows = scale_val * image->rows + 0.5;
            dcols = scale_val * image->columns + 0.5;
            if (drows > (double)ULONG_MAX || dcols > (double)ULONG_MAX)
            {
                rb_raise(rb_eRangeError, "resized image too big");
            }
            rows = (unsigned long) drows;
            columns = (unsigned long) dcols;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, AdaptiveResizeImage, image, columns, rows, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Adaptively sharpens the image by sharpening more intensely near image edges and less intensely
 * far from edges.
 *
 * The {Magick::Image#adaptive_sharpen} method sharpens the image with a Gaussian operator of the
 * given radius and standard deviation (sigma).
 *
 * For reasonable results, radius should be larger than sigma.
 * Use a radius of 0 and adaptive_sharpen selects a suitable radius for you.
 *
 * @overload adaptive_sharpen(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] The radius of the Gaussian in pixels, not counting the center pixel.
 *   @param sigma [Numeric] The standard deviation of the Laplacian, in pixels.
 *     This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_adaptive_sharpen(int argc, VALUE *argv, VALUE self)
{
    return adaptive_method(argc, argv, self, GVL_FUNC(AdaptiveSharpenImage));
}


/**
 * The same as {Magick::Image#adaptive_sharpen} except only the specified channels are sharpened.
 *
 * @overload adaptive_sharpen_channel(radius = 0.0, sigma = 1.0, channel = Magick::AllChannels)
 *   @param radius [Numeric] The radius of the Gaussian in pixels, not counting the center pixel.
 *   @param sigma [Numeric] The standard deviation of the Laplacian, in pixels.
 *     This value cannot be 0.0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload adaptive_sharpen_channel(radius = 0.0, sigma = 1.0, *channels)
 *   @param radius [Numeric] The radius of the Gaussian in pixels, not counting the center pixel.
 *   @param sigma [Numeric] The standard deviation of the Laplacian, in pixels.
 *     This value cannot be 0.0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_adaptive_sharpen_channel(int argc, VALUE *argv, VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return adaptive_channel_method(argc, argv, self, GVL_FUNC(AdaptiveSharpenImage));
#else
    return adaptive_channel_method(argc, argv, self, GVL_FUNC(AdaptiveSharpenImageChannel));
#endif
}


/**
 * Selects an individual threshold for each pixel based on the range of intensity values in its
 * local neighborhood. This allows for thresholding of an image whose global intensity histogram
 * doesn't contain distinctive peaks.
 *
 * @overload adaptive_threshold(width = 3, height = 3, bias = 0)
 *   @param width [Numeric] the width of the local neighborhood, >= 0
 *   @param height [Numeric] the height of the local neighborhood, >= 0.
 *     If the width or height is 0, the result is a copy of the image.
 *   @param bias [Numeric] the mean offset
 *   @return [Magick::Image] a new image
 *   @raise [ArgumentError] if the width or height is negative
 */
VALUE
Image_adaptive_threshold(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    long width = 3, height = 3;
    double bias = 0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 3:
            bias = NUM2DBL(argv[2]);
        case 2:
            height = NUM2LONG(argv[1]);
        case 1:
            width  = NUM2LONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 3)", argc);
    }

    image = rm_check_readable(self);

    // ImageMagick adds the width to the columns of the image. A negative width wraps that sum around,
    // and ImageMagick reads outside of its pixel buffer.
    if (width < 0 || height < 0)
    {
        rb_raise(rb_eArgError, "width and height must be >= 0 (%ldx%ld given)", width, height);
    }

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, AdaptiveThresholdImage, image, (size_t)width, (size_t)height, bias, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Associates a mask with an image that will be used as the destination image in a
 * {Magick::Image#composite} operation.
 *
 * The areas of the destination image that are masked by white pixels will be modified by the
 * {Magick::Image#composite} method, while areas masked by black pixels are unchanged.
 *
 * @param mask [Magick::Image, Magick::ImageList] the composite mask
 * @see Image#mask
 * @see Image#delete_compose_mask
 */
VALUE
Image_add_compose_mask(VALUE self, VALUE mask)
{
    Image *image, *mask_image = NULL;
#if defined(IMAGEMAGICK_6)
    Image *clip_mask = NULL;
#endif

    image = rm_check_frozen(self);
    mask = rm_cur_image(mask);
    mask_image = rm_check_readable(mask);
    image = rm_check_frozen(self);
    if (image->columns != mask_image->columns || image->rows != mask_image->rows)
    {
        rb_raise(rb_eArgError, "mask must be the same size as image");
    }

#if defined(IMAGEMAGICK_7)
    // Since 7.1.0, the white pixels of a composite mask let the image change,
    // so the mask goes in as it is.
    set_pixel_mask(self, CompositePixelMask, mask, mask_image, NULL);
#else
    clip_mask = rm_clone_image(mask_image, mask, self);

    // The clip mask and the mask of the mask image would keep the negation
    // out of some of its pixels.
    if (clip_mask->clip_mask)
    {
        DECLARE_GVL_CALL(unclip_call, SetImageClipMask, clip_mask, NULL);
        unclip_call.update(self).read(mask).destroy(clip_mask).run<void>();
    }
    if (clip_mask->mask)
    {
        DECLARE_GVL_CALL(unmask_call, SetImageMask, clip_mask, NULL);
        unmask_call.update(self).read(mask).destroy(clip_mask).run<void>();
    }
    DECLARE_GVL_CALL(negate_call, NegateImage, clip_mask, MagickFalse);
    negate_call.update(self).read(mask).destroy(clip_mask).run<void>();
    rm_check_image_exception(clip_mask, DestroyOnError);
    DECLARE_GVL_CALL(mask_call, SetImageMask, image, clip_mask);
    mask_call.update(self).destroy(clip_mask).run<void>();
    DestroyImage(clip_mask);
    rm_check_image_exception(image, RetainOnError);
#endif

    RB_GC_GUARD(mask);

    return self;
}


/**
 * Adds random noise to the image. The alpha channel is not changed.
 *
 * @param noise [Magick::NoiseType] the noise
 * @return [Magick::Image] a new image
 */
VALUE
Image_add_noise(VALUE self, VALUE noise)
{
    Image *image, *new_image;
    NoiseType noise_type;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    VALUE_TO_ENUM(noise, noise_type, NoiseType);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, (image->channel_mask & ~AlphaChannel));
    DECLARE_GVL_CALL(call, AddNoiseImage, masked, noise_type, 1.0, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, AddNoiseImage, image, noise_type, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}

/**
 * Adds random noise to the specified channel or channels in the image.
 * The alpha channel is never changed, even if it is specified.
 *
 * @overload add_noise_channel(noise_type, channel = Magick::AllChannels)
 *   @param noise [Magick::NoiseType] the noise
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload add_noise_channel(noise_type, *channels)
 *   @param noise [Magick::NoiseType] the noise
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_add_noise_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    NoiseType noise_type;
    ExceptionInfo *exception;
    ChannelType channels;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There must be 1 remaining argument.
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "missing noise type argument");
    }
    else if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    VALUE_TO_ENUM(argv[0], noise_type, NoiseType);
    channels = (ChannelType)(channels & ~OpacityChannel);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, AddNoiseImage, masked, noise_type, 1.0, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, AddNoiseImageChannel, image, channels, noise_type, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Adds an ICC (a.k.a. ICM), IPTC, or generic profile. If the file contains more than one profile
 * all the profiles are added.
 *
 * @param name [String] The filename of a file containing the profile.
 * @return [Magick::Image] self
 */
VALUE
Image_add_profile(VALUE self, VALUE name)
{
    // ImageMagick code based on the code for the "-profile" option in mogrify.c
    Image *image, *profile_image;
    ImageInfo *info;
    ExceptionInfo *exception;
    char *profile_name;
    char *profile_filename = NULL;
    const StringInfo *profile;

    image = rm_check_frozen(self);

    // ProfileImage issues a warning if something goes wrong.
    profile_filename = StringValueCStr(name);
    image = rm_check_frozen(self);

    info = CloneImageInfo(NULL);
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    profile = GetImageProfile(image, "iptc");
    if (profile)
    {
        info->profile = (void *)CloneStringInfo(profile);
    }
    strlcpy(info->filename, profile_filename, sizeof(info->filename));

    exception = AcquireExceptionInfo();
    profile_image = ReadImage(info, exception);
    DestroyImageInfo(info);
    rm_check_exception(exception, profile_image, DestroyOnError);
    if (!profile_image)
    {
        DestroyExceptionInfo(exception);
        rm_ensure_result(profile_image);
    }
    profile_image = rm_first_image(profile_image);

    ResetImageProfileIterator(profile_image);
    profile_name = GetNextImageProfile(profile_image);
    while (profile_name)
    {
        profile = GetImageProfile(profile_image, profile_name);
        if (profile)
        {
#if defined(IMAGEMAGICK_7)
            DECLARE_GVL_CALL(call, ProfileImage, image, profile_name, GetStringInfoDatum(profile), GetStringInfoLength(profile), exception);
            call.update(self).destroy(profile_image).release(exception).run<void>();
            if (rm_should_raise_exception(exception, RetainExceptionRetention))
#else
            DECLARE_GVL_CALL(call, ProfileImage, image, profile_name, GetStringInfoDatum(profile), GetStringInfoLength(profile), MagickFalse);
            call.update(self).destroy(profile_image).release(exception).run<void>();
            if (rm_should_raise_exception(&image->exception, RetainExceptionRetention))
#endif
            {
                break;
            }
        }
        profile_name = GetNextImageProfile(profile_image);
    }

    DestroyImage(profile_image);
#if defined(IMAGEMAGICK_7)
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DestroyExceptionInfo(exception);
    rm_check_image_exception(image, RetainOnError);
#endif

    return self;
}



/**
 * Get/Set alpha channel.
 *
 * @overload alpha()
 *   Returns true if the alpha channel will be used, false otherwise.
 *   This calling is same as {Magick::Image#alpha?}.
 *   @return [Boolean] true or false
 *   @see Image#alpha?
 *
 * @overload alpha(value)
 *   Activates, deactivates, resets, or sets the alpha channel.
 *   @param value [Magick::AlphaChannelOption] An AlphaChannelOption value
 *   @return [Magick::AlphaChannelOption] the given value
 *
 * - Replaces {Magick::Image#matte=}, {Magick::Image#alpha=}
 * - Originally there was an alpha attribute getter and setter. These are replaced with alpha? and
 *   alpha(type). We still define (but don't document) alpha=. For backward compatibility, if this
 *   method is called without an argument, make it act like the old alpha getter and return true if
 *   the matte channel is active, false otherwise.
 *
 */
VALUE
Image_alpha(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    AlphaChannelOption alpha;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif


    // For backward compatibility, make alpha() act like alpha?
    if (argc == 0)
    {
        return Image_alpha_q(self);
    }
    else if (argc > 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 1)", argc);
    }


    image = rm_check_frozen(self);
    VALUE_TO_ENUM(argv[0], alpha, AlphaChannelOption);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SetImageAlphaChannel, image, alpha, exception);
    call.update(self).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SetImageAlphaChannel, image, alpha);
    call.update(self).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    return argv[0];
}



/**
 * Determine whether the image's alpha channel is activated.
 *
 * @return [Boolean] true if the image's alpha channel is activated
 */
VALUE
Image_alpha_q(VALUE self)
{
    Image *image = rm_check_readable(self);
#if defined(IMAGEMAGICK_7)
    return image->alpha_trait == BlendPixelTrait ? Qtrue : Qfalse;
#else
    return GetImageAlphaChannel(image) ? Qtrue : Qfalse;
#endif
}


/**
 * Transform an image as dictated by the affine matrix argument.
 *
 * @param affine [Magick::AffineMatrix] the affine matrix
 * @return [Magick::Image] a new image
 */
VALUE
Image_affine_transform(VALUE self, VALUE affine)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    AffineMatrix matrix;

    image = rm_check_readable(self);

    // Convert Magick::AffineMatrix to AffineMatrix structure.
    Export_AffineMatrix(&matrix, affine);
    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, AffineTransformImage, image, &matrix, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}

/**
 * Returns the value of the image property identified by key. An image may have any number of
 * properties.
 *
 * Each property is identified by a string (or symbol) key.
 * The property value is a string. ImageMagick predefines some properties, including "Label",
 * "Comment", "Signature", and in some cases "EXIF".
 *
 * With ImageMagick 6, getting a name that begins with "xmp:" removes the properties whose names
 * begin with "fx:". See {Image#properties}.
 *
 * @param key_arg [String, Symbol] the key to get
 * @return [String, nil] property value or nil if key doesn't exist
 * @see Image#[]=
 * @see Image#properties
 */
VALUE
 Image_aref(VALUE self, VALUE key_arg)
{
    Image *image;
    const char *key;
    const char *attr;

    image = rm_check_readable(self);

    switch (TYPE(key_arg))
    {
        case T_NIL:
            return Qnil;

        case T_SYMBOL:
            key = rb_id2name((ID)SYM2ID(key_arg));
            break;

        default:
            key = StringValueCStr(key_arg);
            if (*key == '\0')
            {
                return Qnil;
            }
            break;
    }

    image = rm_check_readable(self);
    if (OBJ_FROZEN(self) && strchr(key, ':'))
    {
        return read_copy(self, Image_aref, rb_str_new_cstr(key));
    }

    if (rm_strcasecmp(key, "EXIF:*") == 0)
    {
        return rm_exif_by_entry(image);
    }
    else if (rm_strcasecmp(key, "EXIF:!") == 0)
    {
        return rm_exif_by_number(image);
    }

    attr = rm_get_property(image, key);
    if (LocaleNCompare(key, "xmp:", 4) == 0)
    {
        // This can add the elements of the XMP profile to the properties again.
        delete_fx_properties(image);
    }
    return attr ? rb_str_new2(attr) : Qnil;
}

/**
 * Sets the value of an image property. An image may have any number of properties.
 *
 * - Specify attr=nil to remove the key from the list.
 * - SetImageProperty normally APPENDS the new value to any existing value. Since this usage is
 *   tremendously counter-intuitive, this function always deletes the existing value before setting
 *   the new value.
 * - There's no use checking the return value since SetImageProperty returns "False" for many
 *   reasons, some legitimate.
 *
 * @param key_arg [String, Symbol] the key to set
 * @param attr_arg [String] the value to which to set it
 * @return [Magick::Image] self
 */
VALUE
Image_aset(VALUE self, VALUE key_arg, VALUE attr_arg)
{
    Image *image;
    const char *key;
    char *attr;
    unsigned int okay;

    image = rm_check_frozen(self);

    attr = NULL;
    if (attr_arg != Qnil)
    {
        attr_arg = rb_str_new_frozen(StringValue(attr_arg));
        attr = StringValueCStr(attr_arg);
    }

    switch (TYPE(key_arg))
    {
        case T_NIL:
            return self;

        case T_SYMBOL:
            key = rb_id2name((ID)SYM2ID(key_arg));
            break;

        default:
            key = StringValueCStr(key_arg);
            if (*key == '\0')
            {
                return self;
            }
            break;
    }

    image = rm_check_frozen(self);

    // Delete existing value. SetImageProperty returns False if
    // the attribute doesn't exist - we don't care.
    rm_set_property(image, key, NULL);
    // Set new value
    if (attr)
    {
        okay = rm_set_property(image, key, attr);
        if (!okay)
        {
            rb_warning("SetImageProperty failed (probably out of memory)");
        }
    }

    RB_GC_GUARD(attr_arg);

    return self;
}


// aliases for common use of structure types; TransposeImage, TransverseImage
typedef GVL_STRUCT_TYPE(TransposeImage) GVL_STRUCT_TYPE(crisscross);

/**
 * Handle #transverse, #transform methods.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @param fp the transverse/transform method to call
 * @return self if bang, otherwise a new image
 */
static VALUE
crisscross(int bang, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    ExceptionInfo *exception;

    image = rm_image_get(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL_FP(call, crisscross, fp, image, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);

}


// aliases for common use of structure types; AutoGammaImage, AutoLevelImage, AutoGammaImageChannel, AutoLevelImageChannel
#if defined(IMAGEMAGICK_7)
typedef GVL_STRUCT_TYPE(AutoGammaImage) GVL_STRUCT_TYPE(auto_channel);
#else
typedef GVL_STRUCT_TYPE(AutoGammaImageChannel) GVL_STRUCT_TYPE(auto_channel);
#endif

/**
 * Handle #auto_gamma_channel, #auto_level_channel methods.
 *
 * No Ruby usage (internal function)
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param fp the channel method to call
 * @return a new image
 */
static VALUE
auto_channel(int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    ChannelType channels;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL_FP(call, auto_channel, fp, new_image, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL_FP(call, auto_channel, fp, new_image, channels);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * "Automagically" adjust the gamma level of an image.
 *
 * @overload auto_gamma_channel(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload auto_gamma_channel(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_auto_gamma_channel(int argc, VALUE *argv, VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return auto_channel(argc, argv, self, GVL_FUNC(AutoGammaImage));
#else
    return auto_channel(argc, argv, self, GVL_FUNC(AutoGammaImageChannel));
#endif
}


/**
 * "Automagically" adjust the color levels of an image.
 *
 * @overload auto_level_channel(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload auto_level_channel(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_auto_level_channel(int argc, VALUE *argv, VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return auto_channel(argc, argv, self, GVL_FUNC(AutoLevelImage));
#else
    return auto_channel(argc, argv, self, GVL_FUNC(AutoLevelImageChannel));
#endif
}


/**
 * Implement mogrify's -auto_orient option automatically orient image based on
 * EXIF orientation value.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see mogrify.c (in ImageMagick 6.2.8)
 */
static VALUE
auto_orient(int bang, VALUE self)
{
    Image *image;
    VALUE new_image;
    VALUE degrees[1];

    image = rm_image_get(self);

    switch (image->orientation)
    {
        case TopRightOrientation:
            new_image = flipflop(bang, self, GVL_FUNC(FlopImage));
            break;

        case BottomRightOrientation:
            degrees[0] = rb_float_new(180.0);
            new_image = rotate(bang, 1, degrees, self);
            break;

        case BottomLeftOrientation:
            new_image = flipflop(bang, self, GVL_FUNC(FlipImage));
            break;

        case LeftTopOrientation:
            new_image = crisscross(bang, self, GVL_FUNC(TransposeImage));
            break;

        case RightTopOrientation:
            degrees[0] = rb_float_new(90.0);
            new_image = rotate(bang, 1, degrees, self);
            break;

        case RightBottomOrientation:
            new_image = crisscross(bang, self, GVL_FUNC(TransverseImage));
            break;

        case LeftBottomOrientation:
            degrees[0] = rb_float_new(270.0);
            new_image = rotate(bang, 1, degrees, self);
            break;

        default:                // Return IMMEDIATELY
            return bang ? Qnil : Image_copy(self);
            break;
    }


    image = rm_image_get(new_image);
    image->orientation = TopLeftOrientation;

    RB_GC_GUARD(new_image);

    return new_image;
}


/**
 * Rotates or flips the image based on the image's EXIF orientation tag.
 *
 * Note that only some models of modern digital cameras can tag an image with the orientation.
 * If the image does not have an orientation tag, or the image is already properly oriented, then
 * {Magick::Image#auto_orient} returns an exact copy of the image.
 *
 * @return [Magick::Image] a new image
 * @see Image#auto_orient!
 */
VALUE
Image_auto_orient(VALUE self)
{
    rm_check_readable(self);
    return auto_orient(False, self);
}


/**
 * Rotates or flips the image based on the image's EXIF orientation tag.
 * Note that only some models of modern digital cameras can tag an image with the orientation.
 * If the image does not have an orientation tag, or the image is already properly oriented, then
 * {Magick::Image#auto_orient!} returns nil.
 *
 * @return [Magick::Image, nil] nil if the image is already properly oriented, otherwise self
 * @see Image#auto_orient
*/
VALUE
Image_auto_orient_bang(VALUE self)
{
    rm_check_frozen(self);
    return auto_orient(True, self);
}


/**
 * Return the name of the background color as a String. The name is in sRGB, even
 * for a CMYK image.
 *
 * @return [String] the background color
 */
VALUE
Image_background_color(VALUE self)
{
    Image *image = rm_check_readable(self);
    return rm_srgb_pixelcolor_to_color_name(image, &image->background_color);
}


/**
 * Set the background color to the specified color spec.
 *
 * @param color [Magick::Pixel, String] the color
 * @return [Magick::Pixel, String] the given color
 */
VALUE
Image_background_color_eq(VALUE self, VALUE color)
{
    Image *image = rm_check_frozen(self);
    PixelColor background_color = image->background_color;

    Color_to_PixelColor(&background_color, color);
    image = rm_check_frozen(self);
    image->background_color = background_color;
    return color;
}


/**
 * Return the number of columns (before transformations).
 *
 * @return [Integer] the number of columns
 */
VALUE
Image_base_columns(VALUE self)
{
    Image *image = rm_check_readable(self);
    return INT2FIX(image->magick_columns);
}

/**
 * Return the image filename (before transformations).
 *
 * @return [String] the base image filename (or the current filename if there is no base)
 */
VALUE
Image_base_filename(VALUE self)
{
    Image *image = rm_check_readable(self);
    if (*image->magick_filename)
    {
        return rb_str_new2(image->magick_filename);
    }
    else
    {
        return rb_str_new2(image->filename);
    }
}

/**
 * Return the number of rows (before transformations).
 *
 * @return [Integer] the number of rows
 */
VALUE
Image_base_rows(VALUE self)
{
    Image *image = rm_check_readable(self);
    return INT2FIX(image->magick_rows);
}


/**
 * Get image bias (used when convolving an image).
 *
 * @return [Float] the image bias in quantum units, so 0.5 or '50%' returns 0.5 * QuantumRange
 */
VALUE
Image_bias(VALUE self)
{
    Image *image;
    double bias = 0.0;

    image = rm_check_readable(self);
#if defined(IMAGEMAGICK_7)
    {
        const char *artifact = GetImageArtifact(image, "convolve:bias");
        if (artifact != (const char *) NULL)
        {
            char *q;

            bias = InterpretLocaleValue(artifact, &q);
            if (*q == '%')
            {
                bias *= ((double) QuantumRange + 1.0) / 100.0;
            }
        }
    }
#else
    bias = image->bias;
#endif
    return rb_float_new(bias);
}


/**
 * Set image bias (used when convolving an image).
 *
 * @param pct [Numeric, String] Either a number between 0.0 and 1.0 or a string in the form "NN%"
 * @return [Numeric, String] the given value
 */
VALUE
Image_bias_eq(VALUE self, VALUE pct)
{
    Image *image;
    double bias;

    rm_check_frozen(self);
    bias = rm_percentage(pct, 1.0) * QuantumRange;
    image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    {
        char artifact[21];

        snprintf(artifact, sizeof(artifact), "%.20g", bias);
        if (!SetImageArtifact(image, "convolve:bias", artifact))
        {
            rb_raise(rb_eNoMemError, "not enough memory to continue");
        }
    }
#else
    image->bias = bias;
#endif

    return pct;
}

/**
 * Changes the value of individual pixels based on the intensity of each pixel channel. The result
 * is a high-contrast image.
 *
 * @overload bilevel_channel(threshold, channel = Magick::AllChannels)
 *   @param threshold [Numeric] The threshold value, a number between 0 and QuantumRange.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload bilevel_channel(threshold, *channels)
 *   @param threshold [Numeric] The threshold value, a number between 0 and QuantumRange.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_bilevel_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    double threshold;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "no threshold specified");
    }

    threshold = NUM2DBL(argv[0]);
    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, BilevelImage, new_image, threshold, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, BilevelImageChannel, new_image, channels, threshold);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Return current black point compensation attribute.
 *
 * @return [Boolean] true or false
 */
VALUE
Image_black_point_compensation(VALUE self)
{
    Image *image;
    const char *attr;
    VALUE value;

    image = rm_check_readable(self);

    attr = rm_get_property(image, BlackPointCompensationKey);
    if (attr && rm_strcasecmp(attr, "true") == 0)
    {
        value = Qtrue;
    }
    else
    {
        value = Qfalse;
    }

    RB_GC_GUARD(value);

    return value;
}


/**
 * Set black point compensation attribute.
 *
 * @param arg [Boolean] true or false
 * @return [Boolean] the given value
 */
VALUE
Image_black_point_compensation_eq(VALUE self, VALUE arg)
{
    Image *image;
    const char *value;

    image = rm_check_frozen(self);
    rm_set_property(image, BlackPointCompensationKey, NULL);
    value = RTEST(arg) ? "true" : "false";
    rm_set_property(image, BlackPointCompensationKey, value);

    return arg;
}


/**
 * Forces all pixels below the threshold into black while leaving all pixels above the threshold
 * unchanged.
 *
 * @overload black_threshold(red)
 *   @param red [Numeric] the number for red channel
 *
 * @overload black_threshold(red, green)
 *   @param red [Numeric] the number for red channel
 *   @param green [Numeric] the number for green channel
 *
 * @overload black_threshold(red, green, blue)
 *   @param red [Numeric] the number for red channel
 *   @param green [Numeric] the number for green channel
 *   @param blue [Numeric] the number for blue channel
 *
 * @overload black_threshold(red, green, blue, alpha:)
 *   @param red [Numeric] the number for red channel
 *   @param green [Numeric] the number for green channel
 *   @param blue [Numeric] the number for blue channel
 *   @param alpha [Numeric] the number for alpha channel
 *
 * @return [Magick::Image] a new image
 * @see Image#white_threshold
 */
VALUE
Image_black_threshold(int argc, VALUE *argv, VALUE self)
{
    return threshold_image(argc, argv, self, GVL_FUNC(BlackThresholdImage));
}


/**
 * Compute offsets using the gravity to determine what the offsets are relative
 * to.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - No return value: modifies x_offset and y_offset directly.
 *
 * @param grav the gravity
 * @param image the destination image
 * @param mark the source image
 * @param x_offset pointer to x offset
 * @param y_offset pointer to y offset
 */
static void
get_relative_offsets(VALUE grav, Image *image, Image *mark, long *x_offset, long *y_offset)
{
    GravityType gravity;

    VALUE_TO_ENUM(grav, gravity, GravityType);

    switch (gravity)
    {
        case NorthEastGravity:
        case EastGravity:
        case SouthEastGravity:
            *x_offset = (long)(image->columns) - (long)(mark->columns) - *x_offset;
            break;
        case NorthGravity:
        case SouthGravity:
        case CenterGravity:
            *x_offset += (long)(image->columns/2) - (long)(mark->columns/2);
            break;
        default:
            break;
    }
    switch (gravity)
    {
        case SouthWestGravity:
        case SouthGravity:
        case SouthEastGravity:
            *y_offset = (long)(image->rows) - (long)(mark->rows) - *y_offset;
            break;
        case EastGravity:
        case WestGravity:
        case CenterGravity:
            *y_offset += (long)(image->rows/2) - (long)(mark->rows/2);
            break;
        case NorthEastGravity:
        case NorthGravity:
        default:
            break;
    }

}


/**
 * Compute watermark offsets from gravity type.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - No return value: modifies x_offset and y_offset directly.
 *
 * @param grav the gravity
 * @param image the destination image
 * @param mark the source image
 * @param x_offset pointer to x offset
 * @param y_offset pointer to y offset
 */
static void
get_offsets_from_gravity(GravityType gravity, Image *image, Image *mark,
                         long *x_offset, long *y_offset)
{

    switch (gravity)
    {
        case ForgetGravity:
        case NorthWestGravity:
            *x_offset = 0;
            *y_offset = 0;
            break;
        case NorthGravity:
            *x_offset = ((long)(image->columns) - (long)(mark->columns)) / 2;
            *y_offset = 0;
            break;
        case NorthEastGravity:
            *x_offset = (long)(image->columns) - (long)(mark->columns);
            *y_offset = 0;
            break;
        case WestGravity:
            *x_offset = 0;
            *y_offset = ((long)(image->rows) - (long)(mark->rows)) / 2;
            break;
        case CenterGravity:
        default:
            *x_offset = ((long)(image->columns) - (long)(mark->columns)) / 2;
            *y_offset = ((long)(image->rows) - (long)(mark->rows)) / 2;
            break;
        case EastGravity:
            *x_offset = (long)(image->columns) - (long)(mark->columns);
            *y_offset = ((long)(image->rows) - (long)(mark->rows)) / 2;
            break;
        case SouthWestGravity:
            *x_offset = 0;
            *y_offset = (long)(image->rows) - (long)(mark->rows);
            break;
        case SouthGravity:
            *x_offset = ((long)(image->columns) - (long)(mark->columns)) / 2;
            *y_offset = (long)(image->rows) - (long)(mark->rows);
            break;
        case SouthEastGravity:
            *x_offset = (long)(image->columns) - (long)(mark->columns);
            *y_offset = (long)(image->rows) - (long)(mark->rows);
            break;
    }
}


/**
 * Called from rb_protect, returns the number if obj is really a numeric value.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the value
 * @return numeric value of obj
 * @todo Make sure that we are really returning the obj here
 */
static VALUE
check_for_long_value(VALUE obj)
{
    return LONG2NUM(NUM2LONG(obj));
}


/**
 * Compute x- and y-offset of source image for a compositing method.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - No return value: modifies x_offset and y_offset directly.
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param dest the destination image
 * @param src the source image
 * @param x_offset pointer to x offset
 * @param y_offset pointer to y offset
 */
static void
get_composite_offsets(int argc, VALUE *argv, VALUE dest, VALUE src,
                      long *x_offset, long *y_offset)
{
    GravityType gravity;
    int exc = 0;

    if (CLASS_OF(argv[0]) == Class_GravityType)
    {
        VALUE_TO_ENUM(argv[0], gravity, GravityType);

        switch (argc)
        {
            // Gravity + offset(s). Offsets are relative to the image edges
            // as specified by the gravity.
            case 3:
                *y_offset = NUM2LONG(argv[2]);
            case 2:
                *x_offset = NUM2LONG(argv[1]);
                get_relative_offsets(argv[0], rm_check_readable(dest), rm_check_readable(src), x_offset, y_offset);
                break;
            case 1:
                // No offsets specified. Compute offset based on the gravity alone.
                get_offsets_from_gravity(gravity, rm_check_readable(dest), rm_check_readable(src), x_offset, y_offset);
                break;
        }
    }
    // Gravity not specified at all. Offsets are measured from the
    // NorthWest corner. The arguments must be numbers.
    else
    {
        rb_protect(check_for_long_value, argv[0], &exc);
        if (exc)
        {
            rb_raise(rb_eTypeError, "expected GravityType, got %s",
                     rb_class2name(CLASS_OF(argv[0])));
        }
        *x_offset = NUM2LONG(argv[0]);
        if (argc > 1)
        {
            *y_offset = NUM2LONG(argv[1]);
        }
    }

}


/**
 * Convert 2 doubles to a blend or dissolve geometry string.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - the geometry buffer needs to be at least 16 characters long.
 *   - For safety's sake this function asserts that it is at least 20 characters
 *     long.
 *   - The percentages must be in the range -1000 < n < 1000. This is far in
 *     excess of what xMagick will allow.
 *
 * @param geometry the geometry
 * @param geometry_l length of geometry
 * @param src_percent source percentage
 * @param dst_percent destination percentage
 */
static void
blend_geometry(char *geometry, size_t geometry_l, double src_percent, double dst_percent)
{
    size_t sz = 0;
    int fw, prec;

    if (fabs(src_percent) >= 1000.0 || fabs(dst_percent) >= 1000.0)
    {
        if (fabs(src_percent) < 1000.0)
        {
            src_percent = dst_percent;
        }
        rb_raise(rb_eArgError, "%g is out of range +/-999.99", src_percent);
    }

    assert(geometry_l >= 20);
    memset(geometry, 0xdf, geometry_l);

    fw = 4;
    prec = 0;
    if (src_percent != floor(src_percent))
    {
        prec = 2;
        fw += 3;
    }

    sz = (size_t)snprintf(geometry, geometry_l, "%*.*f", -fw, prec, src_percent);
    assert(sz < geometry_l);

    sz = strcspn(geometry, " ");

    // if dst_percent was nil don't add to the geometry
    if (dst_percent != -1.0)
    {
        fw = 4;
        prec = 0;
        if (dst_percent != floor(dst_percent))
        {
            prec = 2;
            fw += 3;
        }


        sz += (size_t)snprintf(geometry+sz, geometry_l-sz, "x%*.*f", -fw, prec, dst_percent);
        assert(sz < geometry_l);
        sz = strcspn(geometry, " ");
    }

    if (sz < geometry_l)
    {
        memset(geometry+sz, 0x00, geometry_l-sz);
    }

}


/**
 * Create a composite of an image and an overlay (for blending, dissolving, etc.).
 *
 * No Ruby usage (internal function)
 *
 * @param self the original image
 * @param overlay_obj the overlay
 * @param image_pct image percentage
 * @param overlay_pct overlay percentage
 * @param x_off the x offset
 * @param y_off the y offset
 * @param op the composite operator to use
 * @return a new image
 */
static VALUE
special_composite(VALUE self, VALUE overlay_obj, double image_pct, double overlay_pct,
                  long x_off, long y_off, CompositeOperator op)
{
    Image *image = rm_check_readable(self);
    Image *overlay = rm_check_readable(overlay_obj);
    Image *new_image;
#if defined(IMAGEMAGICK_6)
    Image *source;
#endif
    char geometry[20];
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    blend_geometry(geometry, sizeof(geometry), image_pct, overlay_pct);
    new_image = rm_clone_image(image, self, overlay_obj);
    set_compose_args(new_image, geometry);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, CompositeImage, new_image, overlay, op, MagickTrue, x_off, y_off, exception);
    call.read(self).read(overlay_obj).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    source = compose_args_source(new_image, overlay, geometry);
    DECLARE_GVL_CALL(call, CompositeImage, new_image, op, source, x_off, y_off);
    call.read(self).read(overlay_obj).destroy(new_image).destroy(source).run<void>();
    DestroyImage(source);

    rm_check_image_exception(new_image, DestroyOnError);
#endif
    restore_compose_args(new_image, image);

    return rm_image_new(new_image);
}


/**
 * Adds the overlay image to the target image according to src_percent and dst_percent.
 *
 * - The default value for dst_percent is 100%-src_percent
 *
 * @overload blend(overlay, src_percent, dst_percent, gravity = Magick::NorthWestGravity, x_offset = 0, y_offset = 0)
 *   @param overlay [Magick::Image, Magick::ImageList] The source image for the composite operation.
 *     Either an imagelist or an image. If an imagelist, uses the current image.
 *   @param src_percent [Numeric, String] Either a non-negative number or a string in the form "NN%".
 *     If src_percentage is a number it is interpreted as a percentage.
 *     Both 0.25 and "25%" mean 25%. This argument is required.
 *   @param dst_percent [Numeric, String] Either a non-negative number or a string in the form "NN%".
 *     If src_percentage is a number it is interpreted as a percentage.
 *     Both 0.25 and "25%" mean 25%. This argument may be omitted if no other arguments follow it.
 *     In this case the default is 100%-src_percentage.
 *   @param gravity [Magick::GravityType] the gravity for offset. the offsets are measured from the NorthWest corner by default.
 *   @param x_offset [Numeric] The x-offset. It is measured from the right side of the target image
 *     with NorthEastGravity, EastGravity or SouthEastGravity, from the position that centers the
 *     overlay with NorthGravity, SouthGravity or CenterGravity, and from the left side otherwise.
 *   @param y_offset [Numeric] The y-offset. It is measured from the bottom of the target image
 *     with SouthWestGravity, SouthGravity or SouthEastGravity, from the position that centers the
 *     overlay with WestGravity, EastGravity or CenterGravity, and from the top otherwise.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_blend(int argc, VALUE *argv, VALUE self)
{
    VALUE composite_image, ovly;
    double src_percent, dst_percent;
    long x_offset = 0L, y_offset = 0L;

    rm_check_readable(self);

    if (argc < 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 6)", argc);
    }

    ovly = rm_cur_image(argv[0]);
    rm_check_writable(ovly);

    if (argc > 3)
    {
        get_composite_offsets(argc-3, &argv[3], self, ovly, &x_offset, &y_offset);
        // There must be 3 arguments left
        argc = 3;
    }

    switch (argc)
    {
        case 3:
            dst_percent = rm_percentage(argv[2], 1.0) * 100.0;
            src_percent = rm_percentage(argv[1], 1.0) * 100.0;
            break;
        case 2:
            src_percent = rm_percentage(argv[1], 1.0) * 100.0;
            dst_percent = FMAX(100.0 - src_percent, 0);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 6)", argc);
            break;
    }

    composite_image = special_composite(self, ovly, src_percent, dst_percent,
                                        x_offset, y_offset, BlendCompositeOp);

    RB_GC_GUARD(composite_image);
    RB_GC_GUARD(ovly);

    return composite_image;
}



/**
 * Simulate a scene at nighttime in the moonlight.
 *
 * @overload blue_shift(factor = 1.5)
 *   @param factor [Numeric] Larger values increase the effect.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_blue_shift(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double factor = 1.5;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 1:
            factor = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, BlueShiftImage, image, factor, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Blurs the specified channel.
 * Convolves the image with a Gaussian operator of the given radius and standard deviation (sigma).
 *
 * @overload blur_channel(radius = 0.0, sigma = 1.0, channel = Magick::AllChannels)
 *   @param radius [Numeric] the radius value
 *   @param sigma [Numeric] the sigma value. This value cannot be 0.0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload blur_channel(radius = 0.0, sigma = 1.0, *channels)
 *   @param radius [Numeric] the radius value
 *   @param sigma [Numeric] the sigma value. This value cannot be 0.0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_blur_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    ChannelType channels;
    double radius = 0.0, sigma = 1.0;

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    // There can be 0, 1, or 2 remaining arguments.
    switch (argc)
    {
        case 2:
            sigma = NUM2DBL(argv[1]);
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            raise_ChannelType_error(argv[argc-1]);
    }

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, BlurImage, masked, radius, sigma, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, BlurImageChannel, image, channels, radius, sigma, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Blur the image.
 *
 * @overload blur_image(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] the radius value
 *   @param sigma [Numeric] the sigma value. This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_blur_image(int argc, VALUE *argv, VALUE self)
{
    return effect_image(self, argc, argv, GVL_FUNC(BlurImage));
}


/**
 * Surrounds the image with a border of the specified width, height, and named
 * color.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @param width the width of the border
 * @param height the height of the border
 * @param color the color of the border
 * @return self if bang, otherwise a new image
 * @see Image_border
 * @see Image_border_bang
 */
static VALUE
border(int bang, VALUE self, VALUE width, VALUE height, VALUE color)
{
    Image *image, *clone, *new_image;
    PixelColor new_border;
    ExceptionInfo *exception;
    RectangleInfo rect;

    memset(&rect, 0, sizeof(rect));
    rect.width = NUM2UINT(width);
    rect.height = NUM2UINT(height);
    Color_to_PixelColor(&new_border, color);
    image = bang ? rm_check_frozen(self) : rm_check_readable(self);

    exception = AcquireExceptionInfo();
    clone = shallow_clone(image, exception);
    clone->border_color = new_border;
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, BorderImage, clone, &rect, clone->compose, exception);
#else
    DECLARE_GVL_CALL(call, BorderImage, clone, &rect, exception);
#endif
    if (bang)
    {
        call.update(self);
    }
    else
    {
        call.read(self);
    }
    new_image = call.destroy(clone).release(exception).run<Image *>();
    DestroyImage(clone);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        new_image->border_color = image->border_color;
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}

/**
 * Surrounds the image with a border of the specified width, height, and named color.
 * In-place form of {Image#border}.
 *
 * @param width [Numeric] the width of the border
 * @param height [Numeric] the height of the border
 * @param color [Magick::Pixel, String] the color of the border
 */
VALUE
Image_border_bang(VALUE self, VALUE width, VALUE height, VALUE color)
{
    rm_check_frozen(self);
    return border(True, self, width, height, color);
}


/**
 * Surrounds the image with a border of the specified width, height, and named color.
 *
 * @param width [Numeric] the width of the border
 * @param height [Numeric] the height of the border
 * @param color [Magick::Pixel, String] the color of the border
 * @return [Magick::Image] a new image
 */
VALUE
Image_border(VALUE self, VALUE width, VALUE height, VALUE color)
{
    rm_check_readable(self);
    return border(False, self, width, height, color);
}


/**
 * Return the name of the border color as a String. The name is in sRGB, even for
 * a CMYK image.
 *
 * @return [String] the name of the border color
 */
VALUE
Image_border_color(VALUE self)
{
    Image *image = rm_check_readable(self);
    PixelColor border_color = image_border_color(image);

    return rm_srgb_pixelcolor_to_color_name(image, &border_color);
}


/**
 * Set the border color.
 *
 * @param [Magick::Pixel, String] color the color
 * @return [Magick::Pixel, String] the given color
 */
VALUE
Image_border_color_eq(VALUE self, VALUE color)
{
    Image *image = rm_check_frozen(self);
    PixelColor border_color = image->border_color;

    Color_to_PixelColor(&border_color, color);
    image = rm_check_frozen(self);
#if defined(IMAGEMAGICK_6)
    // The border color has no black, and ImageMagick 6 reads it as RGB.
    if (image->colorspace == CMYKColorspace && rb_typeddata_is_kind_of(color, &rm_pixel_data_type))
    {
        Pixel *pixel;

        TypedData_Get_Struct(color, Pixel, &rm_pixel_data_type, pixel);
        cmyk_pixel_to_rgb(pixel, &border_color);
    }
#endif
    image->border_color = border_color;
    return color;
}


/**
 * Returns the bounding box of an image canvas.
 *
 * @return [Magick::Rectangle] the bounding box
 */
VALUE
Image_bounding_box(VALUE self)
{
    Image *image;
    RectangleInfo box;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    box = GetImageBoundingBox(image, exception);
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    return Import_RectangleInfo(&box);
}


/**
 * Reads an image from an X window.
 * Unless you identify a window to capture via the optional arguments block, when capture is invoked
 * the cursor will turn into a cross. Click the cursor on the window to be captured.
 *
 * @overload capture(silent = false, frame = false, descend = false, screen = false, borders = false)
 *   @param silent [Boolean] If true, suppress the beeps that signal the start and finish of the
 *     capture process.
 *   @param frame [Boolean] If true, include the window frame.
 *   @param descend [Boolean] If true, obtain image by descending window hierarchy.
 *   @param screen [Boolean] If true, specifies that the GetImage request used to obtain the image
 *     should be done on the root window, rather than directly on the specified window. In this way,
 *     you can obtain pieces of other windows that overlap the specified window, and more
 *     importantly, you can capture menus or other popups that are independent windows but appear
 *     over the specified window.
 *   @param borders [Boolean] If true, include the border in the image.
 *
 * @overload capture(silent = false, frame = false, descend = false, screen = false, borders = false)
 *   This yields {Magick::Image::Info} to the block as its argument.
 *   @param silent [Boolean] If true, suppress the beeps that signal the start and finish of the
 *     capture process.
 *   @param frame [Boolean] If true, include the window frame.
 *   @param descend [Boolean] If true, obtain image by descending window hierarchy.
 *   @param screen [Boolean] If true, specifies that the GetImage request used to obtain the image
 *     should be done on the root window, rather than directly on the specified window. In this way,
 *     you can obtain pieces of other windows that overlap the specified window, and more
 *     importantly, you can capture menus or other popups that are independent windows but appear
 *     over the specified window.
 *   @param borders [Boolean] If true, include the border in the image.
 *   @yield [info]
 *   @yieldparam info [Magick::Image::Info]
 *
 * @return [Magick::Image] a new image
 * @example
 *   img = Image.capture { |options|
 *     options.filename = "root"
 *   }
 */
VALUE
Image_capture(int argc, VALUE *argv, VALUE self ATTRIBUTE_UNUSED)
{
    Image *new_image;
    ImageInfo *image_info;
    VALUE info_obj, image_obj;
    XImportInfo ximage_info;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    XGetImportInfo(&ximage_info);
    switch (argc)
    {
        case 5:
            ximage_info.borders = (MagickBooleanType)RTEST(argv[4]);
        case 4:
            ximage_info.screen  = (MagickBooleanType)RTEST(argv[3]);
        case 3:
            ximage_info.descend = (MagickBooleanType)RTEST(argv[2]);
        case 2:
            ximage_info.frame   = (MagickBooleanType)RTEST(argv[1]);
        case 1:
            ximage_info.silent  = (MagickBooleanType)RTEST(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 5)", argc);
            break;
    }

    // Get optional parms.
    // Set info->filename = "root", window ID number or window name,
    //  or nothing to do an interactive capture
    // Set info->server_name to the server name
    // Also info->colorspace, depth, dither, interlace, type
    info_obj = rm_info_new();
    image_info = rm_info_get(info_obj);

    // If an error occurs, IM will call our error handler and we raise an exception.
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    new_image = XImportImage(image_info, &ximage_info, exception);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    new_image = XImportImage(image_info, &ximage_info);
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    rm_ensure_result(new_image);

    rm_set_option_artifacts(new_image, image_info);
    image_obj = rm_image_wrap(new_image);
    rm_sync_image_options(new_image, image_info, image_obj);
    rm_image_set(image_obj, new_image);

    RB_GC_GUARD(info_obj);
    RB_GC_GUARD(image_obj);

    return image_obj;
}


/**
 * This method supports resizing a method by specifying constraints.
 * For example, you can specify that the image should be resized such that the aspect ratio should
 * be retained but the resulting image should be no larger than 640 pixels wide and 480 pixels tall.
 *
 * @param geom_arg [Magick::Geometry, String] the geometry
 * @yield [column, row, image]
 * @yieldparam column [Integer] The desired column size
 * @yieldparam row [Integer] The desired row size
 * @yieldparam image [Magick::Image] self
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 * @example
 *   image.change_geometry!('320x240') { |cols, rows, img|
 *     img.resize!(cols, rows)
 *   }
 * @note {Magick::Image#change_geometry!} is an alias for {Magick::Image#change_geometry}.
 */
VALUE
Image_change_geometry(VALUE self, VALUE geom_arg)
{
    Image *image;
    RectangleInfo rect;
    VALUE geom_str;
    char *geometry;
    unsigned int flags;
    VALUE ary;

    image = rm_check_readable(self);
    geom_str = rb_String(geom_arg);
    geometry = StringValueCStr(geom_str);
    image = rm_check_readable(self);

    memset(&rect, 0, sizeof(rect));

    SetGeometry(image, &rect);
    flags = ParseMetaGeometry(geometry, &rect.x, &rect.y, &rect.width, &rect.height);
    if (flags == NoValue)
    {
        rb_raise(rb_eArgError, "invalid geometry string `%s'", geometry);
    }

    ary = rb_ary_new2(3);
    rb_ary_store(ary, 0, ULONG2NUM(rect.width));
    rb_ary_store(ary, 1, ULONG2NUM(rect.height));
    rb_ary_store(ary, 2, self);

    RB_GC_GUARD(geom_str);
    RB_GC_GUARD(ary);

    return rb_yield(ary);
}


/**
 * Return true if any pixel in the image has been altered since the image was constituted.
 *
 * @return [Boolean] true if altered, false otherwise
 */
VALUE
Image_changed_q(VALUE self)
{
    Image *image = rm_check_readable(self);
    VALUE okay = IsTaintImage(image) ? Qtrue : Qfalse;
    return okay;
}


/**
 * Extract a channel from the image. A channel is a particular color component of each pixel in the
 * image.
 *
 * @param channel_arg [Magick::ChannelType] the type of the channel to extract
 * @return [Magick::Image] a new image
 */
VALUE
Image_channel(VALUE self, VALUE channel_arg)
{
    Image *image, *new_image;
    ChannelType channel;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    VALUE_TO_ENUM(channel_arg, channel, ChannelType);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SeparateImage, image, channel, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    new_image = rm_clone_image(image, self);
    DECLARE_GVL_CALL(call, SeparateImageChannel, new_image, channel);
    call.read(self).destroy(new_image).run<void>();

    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Returns the maximum depth for the specified channel or channels.
 *
 * @overload channel_depth(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload channel_depth(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Integer] the channel depth
 */
VALUE
Image_channel_depth(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    ChannelType channels;
    size_t channel_depth;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // Ensure all arguments consumed.
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, GetImageDepth, masked, exception);
    channel_depth = call.read(self).destroy(masked).release(exception).run<size_t>();
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, GetImageChannelDepth, image, channels, exception);
    channel_depth = call.read(self).release(exception).run<size_t>();
#endif
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    return ULONG2NUM(channel_depth);
}


/**
 * Returns the minimum and maximum intensity values for the specified channel or channels.
 *
 * @overload channel_extrema(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload channel_extrema(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Array<Integer>] The first element in the array is the minimum value. The second element is the
 *   maximum value.
 */
VALUE
Image_channel_extrema(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    ChannelType channels;
    ExceptionInfo *exception;
    size_t min, max;
    VALUE ary;

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    // Ensure all arguments consumed.
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, GetImageExtrema, masked, &min, &max, exception);
    call.read(self).destroy(masked).release(exception).run<void>();
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, GetImageChannelExtrema, image, channels, &min, &max, exception);
    call.read(self).release(exception).run<void>();
#endif
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    ary = rb_ary_new2(2);
    rb_ary_store(ary, 0, ULONG2NUM(min));
    rb_ary_store(ary, 1, ULONG2NUM(max));

    RB_GC_GUARD(ary);

    return ary;
}


/**
 * Returns the mean and standard deviation values for the specified channel or channels.
 *
 * @overload channel_mean(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload channel_mean(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Array<Float>] The first element in the array is the mean value. The second element is the
 *   standard deviation.
 */
VALUE
Image_channel_mean(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    ChannelType channels;
    ExceptionInfo *exception;
    double mean, stddev;
    VALUE ary;

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    // Ensure all arguments consumed.
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, GetImageMean, masked, &mean, &stddev, exception);
    call.read(self).destroy(masked).release(exception).run<void>();
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, GetImageChannelMean, image, channels, &mean, &stddev, exception);
    call.read(self).release(exception).run<void>();
#endif
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    ary = rb_ary_new2(2);
    rb_ary_store(ary, 0, rb_float_new(mean));
    rb_ary_store(ary, 1, rb_float_new(stddev));

    RB_GC_GUARD(ary);

    return ary;
}

/**
 * Return an array of the entropy for the channel.
 *
 * @overload channel_entropy(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload channel_entropy(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Array<Float>] The first element in the array is the average entropy of the selected channels.
 */
VALUE
Image_channel_entropy(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    ChannelType channels;
    ExceptionInfo *exception;
    double entropy;
    VALUE ary;

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    // Ensure all arguments consumed.
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, GetImageEntropy, masked, &entropy, exception);
    call.read(self).destroy(masked).release(exception).run<void>();
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, GetImageChannelEntropy, image, channels, &entropy, exception);
    call.read(self).release(exception).run<void>();
#endif
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    ary = rb_ary_new2(1);
    rb_ary_store(ary, 0, rb_float_new(entropy));

    RB_GC_GUARD(ary);

    return ary;
}


/**
 * Return a new image that is a copy of the input image with the edges highlighted.
 *
 * @overload charcoal(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] The radius of the pixel neighborhood.
 *   @param sigma [Numeric] The standard deviation of the Gaussian, in pixels.
 *     This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_charcoal(int argc, VALUE *argv, VALUE self)
{
    return effect_image(self, argc, argv, GVL_FUNC(CharcoalImage));
}


/**
 * Raises {Magick::DestroyedImageError} if the image has been destroyed. Returns nil otherwise.
 *
 * @return [nil] nil
 * @raise [Magick::DestroyedImageError] raise if the image has been destroyed
 */
VALUE
Image_check_destroyed(VALUE self)
{
    rm_check_readable(self);
    return Qnil;
}


/**
 * Remove a region of an image and collapses the image to occupy the removed portion.
 *
 * @param x [Numeric] x position of start of region
 * @param y [Numeric] y position of start of region
 * @param width [Numeric] width of region
 * @param height [Numeric] height of region
 * @return [Magick::Image] a new image
 */
VALUE
Image_chop(VALUE self, VALUE x, VALUE y, VALUE width, VALUE height)
{
    rm_check_readable(self);
    return xform_image(False, self, x, y, width, height, GVL_FUNC(ChopImage));
}


/**
 * Return the red, green, blue, and white-point chromaticity values as a {Magick::Chromaticity}.
 *
 * @return [Magick::Chromaticity] the chromaticity values
 */
VALUE
Image_chromaticity(VALUE self)
{
    Image *image = rm_check_readable(self);
    return ChromaticityInfo_new(&image->chromaticity);
}


/**
 * Set the red, green, blue, and white-point chromaticity values from a {Magick::Chromaticity}.
 *
 * @param [Magick::Chromaticity] chroma the chromaticity
 * @return [Magick::Chromaticity] the given value
 */
VALUE
Image_chromaticity_eq(VALUE self, VALUE chroma)
{
    Image *image = rm_check_frozen(self);
    ChromaticityInfo chromaticity = image->chromaticity;

    Export_ChromaticityInfo(&chromaticity, chroma);
    image = rm_check_frozen(self);
    image->chromaticity = chromaticity;
    return chroma;
}




/**
 * Replace the channel values in the target image with a lookup of its replacement value in an LUT
 * gradient image.
 *
 * The LUT image should be either a single row or column image of replacement colors.
 * The lookup is controlled by the -interpolate setting, especially for an LUT which is not the full
 * length needed by the IM installed Quality (Q) level.  Good settings for this is the default
 * 'bilinear' or 'bicubic' interpolation setting for a smooth color gradient, or 'integer' for a
 * direct unsmoothed lookup of color values.
 *
 * This method is especially suited to replacing a grayscale image with specific color gradient from
 * the CLUT image.
 *
 * @overload clut_channel(clut_image, channel = Magick::AllChannels)
 *   @param clut_image [Magick::Image, Magick::ImageList] The LUT gradient image.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload clut_channel(clut_image, *channels)
 *   @param clut_image [Magick::Image, Magick::ImageList] The LUT gradient image.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] self
 */
VALUE
Image_clut_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *clut;
    VALUE clut_obj;
    ChannelType channels;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

    // check_destroyed before confirming the arguments
    if (argc >= 1)
    {
        clut_obj = rm_cur_image(argv[0]);
        clut = rm_check_readable(clut_obj);
        channels = extract_channels(&argc, argv);
        if (argc != 1)
        {
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or more)", argc);
        }
    }
    else
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or more)", argc);
    }

    image = rm_check_frozen(self);
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(image, channels);
    DECLARE_GVL_CALL(call, ClutImage, image, clut, image->interpolate, exception);
    okay = call.update(self).restore_mask(image, channel_mask).read(clut_obj).release(exception).run<MagickBooleanType>();
    END_CHANNEL_MASK(image);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, ClutImageChannel, image, channels, clut);
    okay = call.update(self).read(clut_obj).run<MagickBooleanType>();
    rm_check_image_exception(image, RetainOnError);
    rm_check_image_exception(clut, RetainOnError);
#endif
    if (!okay)
    {
        rb_raise(rb_eRuntimeError, "ClutImageChannel failed.");
    }

    RB_GC_GUARD(clut_obj);

    return self;
}


//! Arguments of histogram_to_hash.
struct HistogramToHash_Args {
#if defined(IMAGEMAGICK_7)
    PixelInfo *histogram;   //!< the histogram from GetImageHistogram
#else
    ColorPacket *histogram; //!< the histogram from GetImageHistogram
    bool has_black;         //!< whether the index channel holds black
#endif
    size_t colors;          //!< the number of entries in the histogram
};

/**
 * Make a Hash from the entries of a histogram, so that it can be passed to
 * rb_ensure().
 *
 * No Ruby usage (internal function)
 *
 * @param arg a pointer to a HistogramToHash_Args, cast to a VALUE
 * @return a Hash of Pixel => count
 * @see Image_color_histogram
 */
static VALUE
histogram_to_hash(VALUE arg)
{
    struct HistogramToHash_Args *args = (struct HistogramToHash_Args *)arg;
    VALUE hash = rb_hash_new();
    VALUE pixel = Qnil;
    size_t x;

    for (x = 0; x < args->colors; x++)
    {
#if defined(IMAGEMAGICK_7)
        pixel = Pixel_from_PixelColor(&args->histogram[x]);
#else
        pixel = pixel_from_packet(&args->histogram[x].pixel, args->has_black ? args->histogram[x].index : 0);
#endif
        rb_hash_aset(hash, pixel, ULONG2NUM((unsigned long)args->histogram[x].count));
    }

    RB_GC_GUARD(pixel);

    return hash;
}

/**
 * Free the histogram given to histogram_to_hash, so that it can be passed to
 * rb_ensure().
 *
 * No Ruby usage (internal function)
 *
 * @param arg a pointer to a HistogramToHash_Args, cast to a VALUE
 * @return nil
 * @see Image_color_histogram
 */
static VALUE
free_histogram(VALUE arg)
{
    struct HistogramToHash_Args *args = (struct HistogramToHash_Args *)arg;

    /*
        Christy evidently didn't agree with Bob's memory management.
    */
    RelinquishMagickMemory(args->histogram);

    return Qnil;
}


/**
 * Computes the number of times each unique color appears in the image.
 *
 * @return [Hash<Magick::Pixel, Integer>] Each key in the hash is a pixel representing a color that appears in the image.
 *   The value associated with the key is the number of times that color appears in the image.
 */
VALUE
Image_color_histogram(VALUE self)
{
    Image *image, *dc_copy = NULL;
    size_t colors;
    ExceptionInfo *exception;
#if defined(IMAGEMAGICK_7)
    PixelInfo *histogram;
#else
    ColorPacket *histogram;
    bool has_black;
#endif

    image = rm_check_readable(self);
#if defined(IMAGEMAGICK_6)
    has_black = index_is_black(image);
#endif

    // If image not DirectClass make a DirectClass copy.
    if (image->storage_class != DirectClass)
    {
        dc_copy = rm_clone_image(image, self);
    }

    exception = AcquireExceptionInfo();

    if (dc_copy)
    {
#if defined(IMAGEMAGICK_7)
        DECLARE_GVL_CALL(call, SetImageStorageClass, dc_copy, DirectClass, exception);
#else
        DECLARE_GVL_CALL(call, SetImageStorageClass, dc_copy, DirectClass);
#endif
        call.read(self).destroy(dc_copy).release(exception).run<void>();
        image = dc_copy;
    }

    DECLARE_GVL_CALL(call, GetImageHistogram, image, &colors, exception);
    histogram = call.read(self).destroy(dc_copy).release(exception).free_result().run<decltype(histogram)>();

    // The histogram does not refer to the copy, so it is no longer needed.
    if (dc_copy)
    {
        // Do not trace destruction
        DestroyImage(dc_copy);
    }

    if (rm_should_raise_exception(exception, DestroyExceptionRetention))
    {
        RelinquishMagickMemory(histogram);
        rm_raise_exception(exception);
    }
    if (histogram == NULL)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

#if defined(IMAGEMAGICK_7)
    struct HistogramToHash_Args args = { histogram, colors };
#else
    struct HistogramToHash_Args args = { histogram, has_black, colors };
#endif
    // Pixel#hash, Pixel#eql? or an interrupt such as Thread#raise can raise
    // part way, so free the histogram in either case.
    return rb_ensure(histogram_to_hash, (VALUE)&args, free_histogram, (VALUE)&args);
}


/**
 * Return true if the format is one handled by ImageMagick's META coder. set_profile
 * decodes the profile with the coder of that name, so any other format would run an
 * unrelated decoder (MSL, MVG, SVG, ...) on the profile bytes.
 *
 * No Ruby usage (internal function)
 *
 * @param format the format name
 * @return true if the format is a META profile format, otherwise false
 */
static bool
is_meta_profile_format(const char *format)
{
    static const char *meta_formats[] = {
        "8BIM", "8BIMTEXT", "8BIMWTEXT", "APP1", "APP1JPEG", "EXIF",
        "ICC", "ICM", "IPTC", "IPTCTEXT", "IPTCWTEXT", "XMP"
    };

    for (size_t i = 0; i < sizeof(meta_formats) / sizeof(meta_formats[0]); i++)
    {
        if (rm_strcasecmp(format, meta_formats[i]) == 0)
        {
            return true;
        }
    }
    return false;
}


/**
 * Store all the profiles in the profile in the target image. Called from
 * Image_color_profile_eq and Image_iptc_profile_eq.
 *
 * No Ruby usage (internal function)
 *
 * @param self this object
 * @param name profile name
 * @param profile an IPTC or ICC profile
 * @return self
 */
static VALUE
set_profile(VALUE self, const char *name, VALUE profile)
{
    Image *image, *profile_image;
    ImageInfo *info;
    const MagickInfo *m;
    ExceptionInfo *exception;
    char *profile_name;
    char *profile_blob;
    size_t profile_length;
    const StringInfo *profile_data;

    image = rm_check_frozen(self);

    profile = rb_str_new_frozen(StringValue(profile));
    profile_blob = rm_str2cstr(&profile, &profile_length);
    image = rm_check_frozen(self);

    // Reject the name before GetMagickInfo(), which loads the coder module it names
    // ("*" loads all of them).
    if (!is_meta_profile_format(name))
    {
        rb_raise(rb_eArgError, "unknown name: %s", name);
    }

    exception = AcquireExceptionInfo();
    m = GetMagickInfo(name, exception);
    CHECK_EXCEPTION();
    if (!m || !is_meta_profile_format(m->name))
    {
        DestroyExceptionInfo(exception);
        rb_raise(rb_eArgError, "unknown name: %s", name);
    }

    info = CloneImageInfo(NULL);
    if (!info)
    {
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

    strlcpy(info->magick, m->name, sizeof(info->magick));

    DECLARE_GVL_CALL(call, BlobToImage, info, profile_blob, profile_length, exception);
    profile_image = call.update(self).release(info).release(exception).run<Image *>();
    DestroyImageInfo(info);
    rm_check_exception(exception, profile_image, DestroyOnError);

    ResetImageProfileIterator(profile_image);
    profile_name = GetNextImageProfile(profile_image);
    while (profile_name)
    {
        /* Hack for versions of ImageMagick where the meta coder would change the iptc profile into an 8bim profile */
        if (rm_strcasecmp("8bim", profile_name) == 0 && rm_strcasecmp("iptc", name) == 0)
        {
#if defined(IMAGEMAGICK_7)
            DECLARE_GVL_CALL(call, ProfileImage, image, name, profile_blob, profile_length, exception);
            call.update(self).destroy(profile_image).release(exception).run<void>();
            if (rm_should_raise_exception(exception, RetainExceptionRetention))
#else
            DECLARE_GVL_CALL(call, ProfileImage, image, name, profile_blob, profile_length, MagickFalse);
            call.update(self).destroy(profile_image).release(exception).run<void>();
            if (rm_should_raise_exception(&image->exception, RetainExceptionRetention))
#endif
            {
                break;
            }
        }
        else if (rm_strcasecmp(profile_name, name) == 0)
        {
            profile_data = GetImageProfile(profile_image, profile_name);
            if (profile_data)
            {
#if defined(IMAGEMAGICK_7)
                DECLARE_GVL_CALL(call, ProfileImage, image, name, GetStringInfoDatum(profile_data), GetStringInfoLength(profile_data), exception);
                call.update(self).destroy(profile_image).release(exception).run<void>();
                if (rm_should_raise_exception(exception, RetainExceptionRetention))
#else
                DECLARE_GVL_CALL(call, ProfileImage, image, name, GetStringInfoDatum(profile_data), GetStringInfoLength(profile_data), MagickFalse);
                call.update(self).destroy(profile_image).release(exception).run<void>();
                if (rm_should_raise_exception(&image->exception, RetainExceptionRetention))
#endif
                {
                    break;
                }
            }
        }
        profile_name = GetNextImageProfile(profile_image);
    }

    DestroyImage(profile_image);

#if defined(IMAGEMAGICK_7)
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DestroyExceptionInfo(exception);
    rm_check_image_exception(image, RetainOnError);
#endif

    RB_GC_GUARD(profile);

    return self;
}


/**
 * Return the ICC color profile as a String.
 *
 * - If there is no profile, returns nil.
 * - This method has no real use but is retained for compatibility with earlier releases of RMagick,
 *   where it had no real use either.
 *
 * @return [String, nil] the ICC color profile
 */
VALUE
Image_color_profile(VALUE self)
{
    Image *image;
    const StringInfo *profile;

    image = rm_check_readable(self);
    profile = GetImageProfile(image, "icc");
    if (!profile)
    {
        return Qnil;
    }

    return rb_str_new((char *)profile->datum, (long)profile->length);

}


/**
 * Set the ICC color profile.
 *
 * - Pass nil to remove any existing profile.
 * - Removes any existing profile before adding the new one.
 *
 * @param profile [String, nil] the profile to set
 * @return [String, nil] the given profile
 */
VALUE
Image_color_profile_eq(VALUE self, VALUE profile)
{
    Image_delete_profile(self, rb_str_new2("ICC"));
    if (profile != Qnil)
    {
        set_profile(self, "ICC", profile);
    }
    return profile;
}


/**
 * Change the color value of any pixel that matches target_color and is an immediate neighbor.
 *
 * @param target_color [Magick::Pixel, String] the target color
 * @param fill_color [Magick::Pixel, String] the color to fill
 * @param xv [Numeric] the x position
 * @param yv [Numeric] the y position
 * @param method [Magick::PaintMethod] the method to call
 * @return [Magick::Image] a new image
 * @see Image#opaque
 */
VALUE
Image_color_flood_fill(VALUE self, VALUE target_color, VALUE fill_color,
                       VALUE xv, VALUE yv, VALUE method)
{
    Image *image, *new_image;
    Pixel target;
    DrawInfo *draw_info;
    PixelColor fill;
    long x, y;
    int fill_method;
    MagickPixel target_mpp;
    MagickBooleanType invert;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    // The target and fill args can be either a color name or
    // a Magick::Pixel.
    color_to_image_pixel(image->colorspace, &target, target_color);
#if defined(IMAGEMAGICK_7)
    image = color_to_magickpixel(self, &fill, fill_color);
    rm_set_pixelinfo_alpha(&fill, fill.alpha);
#else
    Color_to_PixelColor(&fill, fill_color);
#endif

    x = NUM2LONG(xv);
    y = NUM2LONG(yv);
    image = rm_check_readable(self);
    if ((unsigned long)x > image->columns || (unsigned long)y > image->rows)
    {
        rb_raise(rb_eArgError, "target out of range. %lux%lu given, image is %" RMIuSIZE "x%" RMIuSIZE "",
                 x, y, image->columns, image->rows);
    }

    VALUE_TO_ENUM(method, fill_method, PaintMethod);
    if (!(fill_method == FloodfillMethod || fill_method == FillToBorderMethod))
    {
        rb_raise(rb_eArgError, "paint method must be FloodfillMethod or "
                 "FillToBorderMethod (%d given)", fill_method);
    }
    if (fill_method == FillToBorderMethod)
    {
        invert = MagickTrue;
        border_color_to_colorspace(image, &target, image->colorspace);
    }
    else
    {
        invert = MagickFalse;
    }

    new_image = rm_clone_image(image, self);

    draw_info = CloneDrawInfo(NULL, NULL);
    if (!draw_info)
    {
        DestroyImage(new_image);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    draw_info->fill = fill;

    rm_init_magickpixel(new_image, &target_mpp);
    target_mpp.red   = (MagickRealType) target.red;
    target_mpp.green = (MagickRealType) target.green;
    target_mpp.blue  = (MagickRealType) target.blue;
#if defined(IMAGEMAGICK_7)
    target_mpp.black = (MagickRealType) target.black;
#else
    target_mpp.index = (MagickRealType) target.black;
#endif

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, FloodfillPaintImage, new_image, draw_info, &target_mpp, x, y, invert, exception);
    call.read(self).destroy(new_image).release(draw_info).release(exception).run<void>();
    DestroyDrawInfo(draw_info);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, FloodfillPaintImage, new_image, DefaultChannels, draw_info, &target_mpp, x, y, invert);
    call.read(self).destroy(new_image).release(draw_info).run<void>();

    DestroyDrawInfo(draw_info);
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Blend the fill color specified by "target" with each pixel in the image. Specify the percentage
 * blend for each r, g, b component.
 *
 * @overload colorize(red, green, blue, target)
 *   @param red [Numeric] The percentage of the fill color red
 *   @param green [Numeric] The percentage of the fill color green
 *   @param blue [Numeric] The percentage of the fill color blue
 *   @param target [Magick::Pixel, String] the color name
 *
 * @overload colorize(red, green, blue, matte, target)
 *   @param red [Numeric] The percentage of the fill color red
 *   @param green [Numeric] The percentage of the fill color green
 *   @param blue [Numeric] The percentage of the fill color blue
 *   @param matte [Numeric] The percentage of the fill color transparency
 *   @param target [Magick::Pixel, String] the color name
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_colorize(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double red, green, blue, matte;
    char opacity[50];
    PixelColor target;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    if (argc == 4)
    {
        red   = floor(100*NUM2DBL(argv[0])+0.5);
        green = floor(100*NUM2DBL(argv[1])+0.5);
        blue  = floor(100*NUM2DBL(argv[2])+0.5);
        Color_to_PixelColor(&target, argv[3]);
        snprintf(opacity, sizeof(opacity), "%f/%f/%f", red, green, blue);
    }
    else if (argc == 5)
    {
        red   = floor(100*NUM2DBL(argv[0])+0.5);
        green = floor(100*NUM2DBL(argv[1])+0.5);
        blue  = floor(100*NUM2DBL(argv[2])+0.5);
        matte = floor(100*NUM2DBL(argv[3])+0.5);
        Color_to_PixelColor(&target, argv[4]);
        snprintf(opacity, sizeof(opacity), "%f/%f/%f/%f", red, green, blue, matte);
    }
    else
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 4 or 5)", argc);
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, ColorizeImage, image, opacity, &target, exception);
#else
    DECLARE_GVL_CALL(call, ColorizeImage, image, opacity, target, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Return the color in the colormap at the specified index. If a new color is specified, replaces
 * the color at the index with the new color. The name is in sRGB, even for a CMYK image.
 *
 * @overload colormap(index)
 *   @param index [Numeric] A number between 0 and the number of colors in the color map. If the
 *     value is out of range, colormap raises an IndexError.  You can get the number of colors in
 *     the color map from the colors attribute.
 *
 * @overload colormap(index, new_color)
 *   @param index [Numeric] A number between 0 and the number of colors in the color map. If the
 *     image has no color map, it is created. If the value is out of range, the color map grows to
 *     include the index, and the other new entries are initialized to zero. An index of 65536 or
 *     more (256 or more with a Q8 build of ImageMagick) raises an IndexError.
 *   @param new_color [Magick::Pixel, String] the color. A color name is converted to CMYK for a CMYK image.
 *   @return [String] the name of the color that new_color replaces
 *
 * @return [String] the name of the color at the specified location in the color map
 */
VALUE
Image_colormap(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    unsigned long idx;
    PixelColor color, new_color;
    Pixel pixel;

    image = rm_check_readable(self);

    // We can handle either 1 or 2 arguments. Nothing else.
    if (argc == 0 || argc > 2)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
    }

    idx = NUM2ULONG(argv[0]);
    // A color map holds at most MaxColormapSize colors, which is QuantumRange + 1
    // only up to Q16.
    if (idx >= MaxColormapSize)
    {
        rb_raise(rb_eIndexError, "index out of range");
    }
    image = rm_check_readable(self);

    // If this is a simple "get" operation, ensure the image has a colormap.
    if (argc == 1)
    {
        if (!image->colormap)
        {
            rb_raise(rb_eIndexError, "image does not contain a colormap");
        }
        // Validate the index

        if (idx > image->colors-1)
        {
            rb_raise(rb_eIndexError, "index out of range");
        }
        return colormap_color_name(image, &image->colormap[idx]);
    }

    // This is a "set" operation. Things are different.

    image = rm_check_frozen(self);

    // Replace with new color? The arg can be either a color name or
    // a Magick::Pixel.
    color_to_image_pixel(image->colorspace, &pixel, argv[1]);
    image = rm_check_frozen(self);
    pixel_to_colormap_color(image, &new_color, &pixel);

    // Handle no colormap or current colormap too small.
    if (!image->colormap || idx > image->colors-1)
    {
        PixelColor black;
        unsigned long i;

        memset(&black, 0, sizeof(black));

        if (!image->colormap)
        {
            image->colormap = (PixelColor *)magick_safe_malloc((idx+1), sizeof(PixelColor));
            image->colors = 0;
        }
        else
        {
            // ResizeQuantumMemory frees the old colormap when it fails, so drop
            // the colormap as AcquireImageColormap does.
            image->colormap = (PixelColor *)ResizeQuantumMemory(image->colormap, (idx+1), sizeof(PixelColor));
            if (!image->colormap)
            {
                image->colors = 0;
                image->storage_class = DirectClass;
                rb_raise(rb_eNoMemError, "not enough memory to continue");
            }
        }

        for (i = image->colors; i <= idx; i++)
        {
            image->colormap[i] = black;
        }
        image->colors = idx+1;
    }

    // Save the current color so we can return it. Set the new color.
    color = image->colormap[idx];
    image->colormap[idx] = new_color;

    return colormap_color_name(image, &color);
}

/**
 * Get the number of colors in the colormap.
 *
 * @return [Integer] the number of colors
 */
VALUE
Image_colors(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(colors, ulong);
}

/**
 * Return the Image pixel interpretation. If the colorspace is RGB the pixels are red, green,
 * blue. If matte is true, then red, green, blue, and index. If it is CMYK, the pixels are cyan,
 * yellow, magenta, black. Otherwise the colorspace is ignored.
 *
 * @return [Magick::ColorspaceType] the colorspace
 */
VALUE
Image_colorspace(VALUE self)
{
    Image *image;

    image = rm_check_readable(self);
    return ColorspaceType_find(image->colorspace);
}


/**
 * Set the image's colorspace.
 *
 * @param colorspace [Magick::ColorspaceType] the colorspace
 * @return [Magick::ColorspaceType] the given colorspace
 */
VALUE
Image_colorspace_eq(VALUE self, VALUE colorspace)
{
    Image *image;
    ColorspaceType new_cs;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);
    VALUE_TO_ENUM(colorspace, new_cs, ColorspaceType);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, TransformImageColorspace, image, new_cs, exception);
    call.update(self).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, TransformImageColorspace, image, new_cs);
    call.update(self).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    return colorspace;
}


/**
 * Get image columns.
 *
 * @return [Integer] the columns
 */
VALUE
Image_columns(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(columns, int);
}


/**
 * Compare one or more channels in two images and returns the specified distortion metric and a
 * comparison image.
 *
 * @overload compare_channel(image, metric, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param metric [Magick::MetricType] The desired distortion metric.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload compare_channel(image, metric, channel = Magick::AllChannels)
 *   When a block is given, compare_channel yields with a block argument you can optionally use to
 *   set attributes. They apply only to this call and are not kept on the image.
 *   - options.highlight_color = color
 *     - Emphasize pixel differences with this color. The default is partially transparent red.
 *   - options.lowlight_color = color
 *     - De-emphasize pixel differences with this color. The default is partially transparent white.
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param metric [Magick::MetricType] The desired distortion metric.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *   @yield [opt_args]
 *   @yieldparam opt_args [Magick::OptionalMethodArguments]
 *
 * @overload compare_channel(image, metric, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param metric [Magick::MetricType] The desired distortion metric.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @overload compare_channel(image, metric, *channels)
 *   When a block is given, compare_channel yields with a block argument you can optionally use to
 *   set attributes. They apply only to this call and are not kept on the image.
 *   - options.highlight_color = color
 *     - Emphasize pixel differences with this color. The default is partially transparent red.
 *   - options.lowlight_color = color
 *     - De-emphasize pixel differences with this color. The default is partially transparent white.
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param metric [Magick::MetricType] The desired distortion metric.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *   @yield [opt_args]
 *   @yieldparam opt_args [Magick::OptionalMethodArguments]
 *
 * @return [Array] The first element is a difference image, the second is the value of the
 *   computed distortion represented as a Float.
 */
VALUE
Image_compare_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *r_image, *difference_image;
#if defined(IMAGEMAGICK_6)
    Image *clone;
#endif
    double distortion;
    VALUE ary, ref, artifacts;
    MetricType metric_type;
    ChannelType channels;
    ExceptionInfo *exception;

    rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    if (argc > 2)
    {
        raise_ChannelType_error(argv[argc-1]);
    }
    if (argc != 2)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or more)", argc);
    }

    artifacts = rm_get_optional_arguments(self);

    ref = rm_cur_image(argv[0]);
    r_image = rm_check_readable(ref);

    VALUE_TO_ENUM(argv[1], metric_type, MetricType);

    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    set_optional_arguments(masked, artifacts, exception);
    DECLARE_GVL_CALL(call, CompareImages, masked, r_image, metric_type, &distortion, exception);
    difference_image = call.read(self).destroy(masked).read(ref).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(difference_image);
    END_CHANNEL_CLONE(masked);
#else
    clone = shallow_clone(image, exception);
    set_optional_arguments(clone, artifacts, exception);
    DECLARE_GVL_CALL(call, CompareImageChannels, clone, r_image, channels, metric_type, &distortion, exception);
    difference_image = call.read(self).destroy(clone).read(ref).release(exception).run<Image *>();
    DestroyImage(clone);
#endif
    // Do this before a warning is written, since another thread can destroy the image then.
    restore_optional_arguments(difference_image, image, artifacts, exception);
    rm_check_exception(exception, difference_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    ary = rb_ary_new2(2);
    rb_ary_store(ary, 0, rm_image_new(difference_image));
    rb_ary_store(ary, 1, rb_float_new(distortion));

    RB_GC_GUARD(ary);
    RB_GC_GUARD(ref);
    RB_GC_GUARD(artifacts);

    return ary;
}


/**
 * Return the composite operator attribute.
 *
 * @return [Magick::CompositeOperator] the composite operator
 */
VALUE
Image_compose(VALUE self)
{
    Image *image = rm_check_readable(self);
    return CompositeOperator_find(image->compose);
}


/**
 * Set the composite operator attribute.
 *
 * @param compose_arg [Magick::CompositeOperator] the composite operator
 * @return [Magick::CompositeOperator] the given value
 */
VALUE
Image_compose_eq(VALUE self, VALUE compose_arg)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(compose_arg, image->compose, CompositeOperator);
    return compose_arg;
}

/**
 * Call CompositeImage.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - The other image can be either an Image or an Image.
 *   - The use of the GravityType to position the composited image is based on
 *     Magick++.
 *   - The `gravity' argument has the same effect as the -gravity option does in
 *     the `composite' utility.
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param channels
 * @return self if bang, otherwise new composited image
 * @see Image_composite
 * @see Image_composite_bang
 */
static VALUE
composite(int bang, int argc, VALUE *argv, VALUE self, ChannelType channels, const char *compose_args = NULL)
{
    Image *image, *new_image;
    Image *comp_image;
    CompositeOperator composite_op = UndefinedCompositeOp;
    GravityType gravity;
    VALUE comp;
    signed long x_offset = 0;
    signed long y_offset = 0;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    if (bang)
    {
        rm_check_frozen(self);
    }
    if (argc < 3 || argc > 5)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 3, 4, or 5)", argc);
    }


    comp = rm_cur_image(argv[0]);
    comp_image = rm_check_readable(comp);
    RB_GC_GUARD(comp);

    switch (argc)
    {
        case 3:                 // argv[1] is gravity, argv[2] is composite_op
            VALUE_TO_ENUM(argv[1], gravity, GravityType);
            VALUE_TO_ENUM(argv[2], composite_op, CompositeOperator);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);

            // convert gravity to x, y offsets
            switch (gravity)
            {
                case ForgetGravity:
                case NorthWestGravity:
                    x_offset = 0;
                    y_offset = 0;
                    break;
                case NorthGravity:
                    x_offset = ((long)(image->columns) - (long)(comp_image->columns)) / 2;
                    y_offset = 0;
                    break;
                case NorthEastGravity:
                    x_offset = (long)(image->columns) - (long)(comp_image->columns);
                    y_offset = 0;
                    break;
                case WestGravity:
                    x_offset = 0;
                    y_offset = ((long)(image->rows) - (long)(comp_image->rows)) / 2;
                    break;
                case CenterGravity:
                default:
                    x_offset = ((long)(image->columns) - (long)(comp_image->columns)) / 2;
                    y_offset = ((long)(image->rows) - (long)(comp_image->rows)) / 2;
                    break;
                case EastGravity:
                    x_offset = (long)(image->columns) - (long)(comp_image->columns);
                    y_offset = ((long)(image->rows) - (long)(comp_image->rows)) / 2;
                    break;
                case SouthWestGravity:
                    x_offset = 0;
                    y_offset = (long)(image->rows) - (long)(comp_image->rows);
                    break;
                case SouthGravity:
                    x_offset = ((long)(image->columns) - (long)(comp_image->columns)) / 2;
                    y_offset = (long)(image->rows) - (long)(comp_image->rows);
                    break;
                case SouthEastGravity:
                    x_offset = (long)(image->columns) - (long)(comp_image->columns);
                    y_offset = (long)(image->rows) - (long)(comp_image->rows);
                    break;
            }
            break;

        case 4:                 // argv[1], argv[2] is x_off, y_off,
            // argv[3] is composite_op
            x_offset = NUM2LONG(argv[1]);
            y_offset = NUM2LONG(argv[2]);
            VALUE_TO_ENUM(argv[3], composite_op, CompositeOperator);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            comp_image = rm_check_readable(comp);
            break;

        case 5:
            VALUE_TO_ENUM(argv[1], gravity, GravityType);
            x_offset = NUM2LONG(argv[2]);
            y_offset = NUM2LONG(argv[3]);
            VALUE_TO_ENUM(argv[4], composite_op, CompositeOperator);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            comp_image = rm_check_readable(comp);

            switch (gravity)
            {
                case NorthEastGravity:
                case EastGravity:
                case SouthEastGravity:
                    x_offset = ((long)(image->columns) - (long)(comp_image->columns)) - x_offset;
                    break;
                case NorthGravity:
                case SouthGravity:
                case CenterGravity:
                    x_offset += (long)(image->columns/2) - (long)(comp_image->columns/2);
                    break;
                default:
                    break;
            }
            switch (gravity)
            {
                case SouthWestGravity:
                case SouthGravity:
                case SouthEastGravity:
                    y_offset = ((long)(image->rows) - (long)(comp_image->rows)) - y_offset;
                    break;
                case EastGravity:
                case WestGravity:
                case CenterGravity:
                    y_offset += (long)(image->rows/2) - (long)(comp_image->rows/2);
                    break;
                case NorthEastGravity:
                case NorthGravity:
                default:
                    break;
            }
            break;

    }

    if (bang)
    {
#if defined(IMAGEMAGICK_7)
        exception = AcquireExceptionInfo();
        BEGIN_CHANNEL_MASK(image, channels);
        DECLARE_GVL_CALL(call, CompositeImage, image, comp_image, composite_op, MagickTrue, x_offset, y_offset, exception);
        call.update(self).restore_mask(image, channel_mask).read(comp).release(exception).run<void>();
        END_CHANNEL_MASK(image);
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
#else
        DECLARE_GVL_CALL(call, CompositeImageChannel, image, channels, composite_op, comp_image, x_offset, y_offset);
        call.update(self).read(comp).run<void>();
        rm_check_image_exception(image, RetainOnError);
#endif

        return self;
    }
    else
    {
        new_image = rm_clone_image(image, self, comp);
        if (compose_args)
        {
            set_compose_args(new_image, compose_args);
        }

#if defined(IMAGEMAGICK_7)
        exception = AcquireExceptionInfo();
        BEGIN_CHANNEL_MASK(new_image, channels);
        DECLARE_GVL_CALL(call, CompositeImage, new_image, comp_image, composite_op, MagickTrue, x_offset, y_offset, exception);
        call.read(self).read(comp).destroy(new_image).release(exception).run<void>();
        END_CHANNEL_MASK(new_image);
        rm_check_exception(exception, new_image, DestroyOnError);
        DestroyExceptionInfo(exception);
#else
        Image *source = compose_args ? compose_args_source(new_image, comp_image, compose_args) : comp_image;
        DECLARE_GVL_CALL(call, CompositeImageChannel, new_image, channels, composite_op, source, x_offset, y_offset);
        call.read(self).read(comp).destroy(new_image).destroy(source != comp_image ? source : NULL).run<void>();
        if (source != comp_image)
        {
            DestroyImage(source);
        }
        rm_check_image_exception(new_image, DestroyOnError);
#endif
        if (compose_args)
        {
            restore_compose_args(new_image, image);
        }

        return rm_image_new(new_image);
    }
}


/**
 * Composites src onto dest using the specified composite operator.
 * In-place form of {Magick::Image#composite}.
 *
 * @overload composite!(image, x_off, y_off, composite_op)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *
 * @overload composite!(image, gravity, composite_op)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *
 * @overload composite!(image, gravity, x_off, y_off, composite_op)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator.
 *
 * @return [Magick::Image] a new image
 * @see Image#composite
 */
VALUE
Image_composite_bang(int argc, VALUE *argv, VALUE self)
{
    return composite(True, argc, argv, self, DefaultChannels);
}


/**
 * Composites src onto dest using the specified composite operator.
 *
 * @overload composite(image, x_off, y_off, composite_op)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *
 * @overload composite(image, gravity, composite_op)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *
 * @overload composite(image, gravity, x_off, y_off, composite_op)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator.
 *
 * @return [Magick::Image] a new image
 * @see Image#composite!
 */
VALUE
Image_composite(int argc, VALUE *argv, VALUE self)
{
    return composite(False, argc, argv, self, DefaultChannels);
}


/**
 * Composite the source over the destination image as dictated by the affine transform.
 *
 * @param source [Magick::Image, Magick::ImageList] the source image
 * @param affine_matrix [Magick::AffineMatrix] affine transform matrix
 * @return [Magick::Image] a new image
 */
VALUE
Image_composite_affine(VALUE self, VALUE source, VALUE affine_matrix)
{
    Image *image, *composite_image, *new_image;
    AffineMatrix affine;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    source = rm_cur_image(source);
    composite_image = rm_check_readable(source);

    Export_AffineMatrix(&affine, affine_matrix);
    image = rm_check_readable(self);
    composite_image = rm_check_readable(source);
    new_image = rm_clone_image(image, self, source);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, DrawAffineImage, new_image, composite_image, &affine, exception);
    call.read(self).read(source).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, DrawAffineImage, new_image, composite_image, &affine);
    call.read(self).read(source).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    RB_GC_GUARD(source);

    return rm_image_new(new_image);
}


/**
 * Call CompositeImageChannel.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Default channel is AllChannels
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_composite_channel
 * @see Image_composite_channel_bang
 */
static VALUE
composite_channel(int bang, int argc, VALUE *argv, VALUE self)
{
    ChannelType channels;

    // Check destroyed before validating the arguments
    rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There must be 3, 4, or 5 remaining arguments.
    if (argc < 3)
    {
        rb_raise(rb_eArgError, "composite operator not specified");
    }
    else if (argc > 5)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    return composite(bang, argc, argv, self, channels);
}


/**
 * Composite the source over the destination image, changing only the specified channels of the
 * destination. The arguments before the channels are the same as those of {Image#composite}.
 *
 * @overload composite_channel(image, x_off, y_off, composite_op, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_channel(image, x_off, y_off, composite_op, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @overload composite_channel(image, gravity, composite_op, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_channel(image, gravity, composite_op, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @overload composite_channel(image, gravity, x_off, y_off, composite_op, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_channel(image, gravity, x_off, y_off, composite_op, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 * @see Image#composite
 */
VALUE
Image_composite_channel(int argc, VALUE *argv, VALUE self)
{
    return composite_channel(False, argc, argv, self);
}


/**
 * Composite the source over the destination image, changing only the specified channels of the
 * destination. In-place form of {Image#composite_channel}.
 *
 * @overload composite_channel!(image, x_off, y_off, composite_op, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_channel!(image, x_off, y_off, composite_op, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @overload composite_channel!(image, gravity, composite_op, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_channel!(image, gravity, composite_op, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @overload composite_channel!(image, gravity, x_off, y_off, composite_op, channel = Magick::AllChannels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_channel!(image, gravity, x_off, y_off, composite_op, *channels)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param gravity [Magick::GravityType] A GravityType value that specifies the location of img on
 *     image.
 *   @param x_off [Numeric] the x-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param y_off [Numeric] the y-offset of the composited image, measured from the upper-left
 *     corner of the image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] self
 * @see Image#composite_channel
 * @see Image#composite!
 */
VALUE
Image_composite_channel_bang(int argc, VALUE *argv, VALUE self)
{
    return composite_channel(True, argc, argv, self);
}


/**
 * Merge the source and destination images according to the formula
 *   a*Sc*Dc + b*Sc + c*Dc + d
 * where Sc is the source pixel and Dc is the destination pixel.
 *
 * @overload composite_mathematics(image, a, b, c, d, gravity)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param a [Numeric] See the description.
 *   @param b [Numeric] See the description.
 *   @param c [Numeric] See the description.
 *   @param d [Numeric] See the description.
 *   @param gravity [Magick::GravityType] the gravity type
 *
 * @overload composite_mathematics(image, a, b, c, d, x_off, y_off)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param a [Numeric] See the description.
 *   @param b [Numeric] See the description.
 *   @param c [Numeric] See the description.
 *   @param d [Numeric] See the description.
 *   @param x_off [Numeric] The x-offset of the composited image, measured relative to the gravity
 *     argument.
 *   @param y_off [Numeric] The y-offset of the composited image, measured relative to the gravity
 *     argument.
 *
 * @overload composite_mathematics(image, a, b, c, d, gravity, x_off, y_off)
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param a [Numeric] See the description.
 *   @param b [Numeric] See the description.
 *   @param c [Numeric] See the description.
 *   @param d [Numeric] See the description.
 *   @param gravity [Magick::GravityType] the gravity type
 *   @param x_off [Numeric] The x-offset of the composited image, measured relative to the gravity
 *     argument.
 *   @param y_off [Numeric] The y-offset of the composited image, measured relative to the gravity
 *     argument.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_composite_mathematics(int argc, VALUE *argv, VALUE self)
{
    VALUE args[5];
    signed long x_off = 0L;
    signed long y_off = 0L;
    GravityType gravity = NorthWestGravity;
    char compose_args[200];

    rm_check_readable(self);

    switch (argc)
    {
        case 8:
            VALUE_TO_ENUM(argv[5], gravity, GravityType);
            x_off = NUM2LONG(argv[6]);
            y_off = NUM2LONG(argv[7]);
            break;
        case 7:
            x_off = NUM2LONG(argv[5]);
            y_off = NUM2LONG(argv[6]);
            break;
        case 6:
            VALUE_TO_ENUM(argv[5], gravity, GravityType);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (got %d, expected 6 to 8)", argc);
            break;
    }

    snprintf(compose_args, sizeof(compose_args), "%-.16g,%-.16g,%-.16g,%-.16g", NUM2DBL(argv[1]), NUM2DBL(argv[2]), NUM2DBL(argv[3]), NUM2DBL(argv[4]));

    // Call composite(False, gravity, x_off, y_off, MathematicsCompositeOp, DefaultChannels)
    args[0] = argv[0];
    args[1] = GravityType_find(gravity);
    args[2] = LONG2FIX(x_off);
    args[3] = LONG2FIX(y_off);
    args[4] = CompositeOperator_find(MathematicsCompositeOp);

    return composite(False, 5, args, self, DefaultChannels, compose_args);
}


/**
 * Emulate the -tile option to the composite command.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Default composite_op is Magick::OverCompositeOp
 *   - Default channel is AllChannels
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_composite_tiled
 * @see Image_composite_tiled_bang
 * @see wand/composite.c in ImageMagick (6.2.4)
 */
static VALUE
composite_tiled(int bang, int argc, VALUE *argv, VALUE self)
{
    Image *image;
    Image *comp_image;
    VALUE comp;
    CompositeOperator composite_op = OverCompositeOp;
    long x, y;
    unsigned long columns;
    ChannelType channels;
    MagickStatusType status;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    // Ensure image and composite_image aren't destroyed.
    if (bang)
    {
        image = rm_check_frozen(self);
    }
    else
    {
        image = rm_check_readable(self);
    }

    channels = extract_channels(&argc, argv);

    switch (argc)
    {
        case 2:
            VALUE_TO_ENUM(argv[1], composite_op, CompositeOperator);
        case 1:
            break;
        case 0:
            rb_raise(rb_eArgError, "wrong number of arguments (0 for 1 or more)");
            break;
        default:
            raise_ChannelType_error(argv[argc-1]);
            break;
    }

    comp = rm_cur_image(argv[0]);
    comp_image = rm_check_readable(comp);
    image = bang ? rm_check_frozen(self) : rm_check_readable(self);

    if (!bang)
    {
        image = rm_clone_image(image, self, comp);
    }

    status = MagickTrue;
    columns = comp_image->columns;

    // Writing a warning can let another thread destroy the images, so read the
    // sizes that the loop needs before the first composite can warn.
    unsigned long comp_rows = comp_image->rows;
    unsigned long image_columns = image->columns;
    unsigned long image_rows = image->rows;

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
#endif

    // Tile
    for (y = 0; y < (long) image_rows; y += comp_rows)
    {
        for (x = 0; status == MagickTrue && x < (long) image_columns; x += columns)
        {
#if defined(IMAGEMAGICK_7)
            BEGIN_CHANNEL_MASK(image, channels);
            DECLARE_GVL_CALL(call, CompositeImage, image, comp_image, composite_op, MagickTrue, x, y, exception);
            status = call.read(comp).hold(bang ? self : Qnil, true).keep_thread().restore_mask(image, channel_mask).destroy(bang ? NULL : image).release(exception).run<MagickBooleanType>();
            END_CHANNEL_MASK(image);
            rm_check_exception(exception, image, bang ? RetainOnError: DestroyOnError);
#else
            DECLARE_GVL_CALL(call, CompositeImageChannel, image, channels, composite_op, comp_image, x, y);
            status = call.read(comp).hold(bang ? self : Qnil, true).keep_thread().destroy(bang ? NULL : image).run<MagickBooleanType>();
            rm_check_image_exception(image, bang ? RetainOnError: DestroyOnError);
#endif
        }
    }

#if defined(IMAGEMAGICK_7)
    DestroyExceptionInfo(exception);
#endif

    RB_GC_GUARD(comp);

    return bang ? self : rm_image_new(image);
}


/**
 * Composites multiple copies of the source image across and down the image,
 * producing the same results as ImageMagick's composite command with the -tile option.
 *
 * @overload composite_tiled(src, composite_op = Magick::OverCompositeOp, channel = Magick::AllChannels)
 *   @param src [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_tiled(src, composite_op = Magick::OverCompositeOp, *channels)
 *   @param src [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 * @see Image#composite_tiled!
 */
VALUE
Image_composite_tiled(int argc, VALUE *argv, VALUE self)
{
    return composite_tiled(False, argc, argv, self);
}


/**
 * Composites multiple copies of the source image across and down the image, producing the same
 * results as ImageMagick's composite command with the -tile option.
 * In-place form of {Magick::Image#composite_tiled}.
 *
 * @overload composite_tiled!(src, composite_op = Magick::OverCompositeOp, channel = Magick::AllChannels)
 *   @param src [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload composite_tiled!(src, composite_op = Magick::OverCompositeOp, *channels)
 *   @param src [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param composite_op [Magick::CompositeOperator] the composite operator
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 * @see Image#composite_tiled
 */
VALUE
Image_composite_tiled_bang(int argc, VALUE *argv, VALUE self)
{
    return composite_tiled(True, argc, argv, self);
}


/**
 * Get the compression attribute.
 *
 * @return [Magick::CompressionType] the compression
 */
VALUE
Image_compression(VALUE self)
{
    Image *image = rm_check_readable(self);
    return CompressionType_find(image->compression);
}

/**
 * Set the compression attribute.
 *
 * @param compression [Magick::CompressionType] the compression
 * @return [Magick::CompressionType] the given compression
 */
VALUE
Image_compression_eq(VALUE self, VALUE compression)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(compression, image->compression, CompressionType);
    return compression;
}

/**
 * Removes duplicate or unused entries in the colormap.
 * Only PseudoClass images have a colormap.
 * If the image is DirectClass then compress_colormap! leaves it unchanged.
 *
 * @return [Magick::Image] self
 */
VALUE
Image_compress_colormap_bang(VALUE self)
{
    Image *image;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, CompressImageColormap, image, exception);
    okay = call.update(self).release(exception).run<MagickBooleanType>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, CompressImageColormap, image);
    okay = call.update(self).run<MagickBooleanType>();
    rm_check_image_exception(image, RetainOnError);
#endif
    if (!okay)
    {
        rb_warning("CompressImageColormap failed (probably DirectClass image)");
    }

    return self;
}

// A pixel buffer that the GC owns without scanning it. The GC scans an ALLOCV
// buffer for references, and nothing frees an ALLOC_N one in the child of a
// fork made during a call, where the calling thread does not exist.
struct PixelBuffer {
    void *pixels;
    size_t size;
};


static void
pixel_buffer_free(void *ptr)
{
    PixelBuffer *buffer = (PixelBuffer *)ptr;

    xfree(buffer->pixels);
    xfree(buffer);
}


static size_t
pixel_buffer_memsize(const void *ptr)
{
    const PixelBuffer *buffer = (const PixelBuffer *)ptr;

    return sizeof(PixelBuffer) + (buffer->pixels ? buffer->size : 0);
}


static const rb_data_type_t pixel_buffer_data_type = {
    "Magick::PixelBuffer",
    { NULL, pixel_buffer_free, pixel_buffer_memsize, },
    0, 0,
    RUBY_TYPED_FREE_IMMEDIATELY,
};


// A buffer of up to this size lives on the caller's stack, as with ALLOCV, so
// that a small call makes no object.
#define PIXEL_BUFFER_STACK_SIZE 1024

union PixelBufferStack {
    double f[PIXEL_BUFFER_STACK_SIZE / sizeof(double)];
    Quantum q[PIXEL_BUFFER_STACK_SIZE / sizeof(Quantum)];
};


static VALUE
pixel_buffer_new(size_t count, StorageType type, PixelBufferStack *stack, void **pixels)
{
    size_t size = type == DoublePixel ? sizeof(double) : sizeof(Quantum);
    PixelBuffer *buffer;
    VALUE obj;

    if (count <= PIXEL_BUFFER_STACK_SIZE / size)
    {
        // Assigning to an element through the union member makes that member
        // active, before the caller uses it through a pointer.
        if (type == DoublePixel)
        {
            stack->f[0] = 0.0;
            *pixels = stack->f;
        }
        else
        {
            stack->q[0] = 0;
            *pixels = stack->q;
        }
        return Qnil;
    }
    obj = TypedData_Make_Struct(0, PixelBuffer, &pixel_buffer_data_type, buffer);
    buffer->pixels = ruby_xmalloc2(count, size);
    buffer->size = count * size;
    *pixels = buffer->pixels;
    return obj;
}


static VALUE
pixel_buffer_release(VALUE obj)
{
    PixelBuffer *buffer;

    if (NIL_P(obj))
    {
        return Qnil;
    }
    TypedData_Get_Struct(obj, PixelBuffer, &pixel_buffer_data_type, buffer);
    xfree(buffer->pixels);
    buffer->pixels = NULL;
    return Qnil;
}


static void
pixel_buffer_cleanup(void *obj, intptr_t arg ATTRIBUTE_UNUSED)
{
    pixel_buffer_release((VALUE)obj);
}


struct Constitute_Args {
    VALUE pixels_arg;
    VALUE pixel0;
    VALUE pixel_class;
    long npixels;
    size_t width;
    size_t height;
    const char *map;
    StorageType stg_type;
    void *pixels;
};


static VALUE
constitute_image(VALUE arg)
{
    Constitute_Args *args = (Constitute_Args *)arg;
    double *fpixels = (double *)args->pixels;
    Quantum *ipixels = (Quantum *)args->pixels;
    Image *new_image;
    VALUE pixel;
    long x;
    ExceptionInfo *exception;

    // Convert the array elements to the appropriate C type, store in pixel
    // buffer.
    for (x = 0; x < args->npixels; x++)
    {
        pixel = rb_ary_entry(args->pixels_arg, x);
        if (rb_obj_is_kind_of(pixel, args->pixel_class) != Qtrue)
        {
            rb_raise(rb_eTypeError, "element %ld in pixel array is %s, expected %s",
                     x, rb_class2name(CLASS_OF(pixel)), rb_class2name(CLASS_OF(args->pixel0)));
        }
        if (args->pixel_class == rb_cFloat)
        {
            double value = NUM2DBL(pixel);

            if (!(value >= 0.0 && value <= 1.0))
            {
                rb_raise(rb_eArgError, "element %ld is out of range [0..1]: %" PRIsVALUE, x, pixel);
            }
            fpixels[x] = value;
        }
        else
        {
            ipixels[x] = APP2QUANTUM(pixel);
        }
    }

    // This is based on ConstituteImage in IM 5.5.7
    new_image = rm_acquire_image((ImageInfo *) NULL);
    if (!new_image)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue.");
    }

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(extent_call, SetImageExtent, new_image, args->width, args->height, exception);
    extent_call.destroy(new_image).release(exception).run<void>();
#else
    DECLARE_GVL_CALL(extent_call, SetImageExtent, new_image, args->width, args->height);
    extent_call.destroy(new_image).run<void>();
    exception = &new_image->exception;
#endif

    if (rm_should_raise_exception(exception, RetainExceptionRetention))
    {
#if defined(IMAGEMAGICK_7)
        DestroyImage(new_image);
        rm_raise_exception(exception);
#else
        rm_check_image_exception(new_image, DestroyOnError);
#endif
    }

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(background_call, SetImageBackgroundColor, new_image, exception);
    background_call.destroy(new_image).release(exception).run<void>();
#else
    DECLARE_GVL_CALL(background_call, SetImageBackgroundColor, new_image);
    background_call.destroy(new_image).run<void>();
    exception = &new_image->exception;
#endif

    if (rm_should_raise_exception(exception, RetainExceptionRetention))
    {
#if defined(IMAGEMAGICK_7)
        DestroyImage(new_image);
        rm_raise_exception(exception);
#else
        rm_check_image_exception(new_image, DestroyOnError);
#endif
    }

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(import_call, ImportImagePixels, new_image, 0, 0, args->width, args->height, args->map, args->stg_type, (const void *)args->pixels, exception);
    import_call.destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(import_call, ImportImagePixels, new_image, 0, 0, args->width, args->height, args->map, args->stg_type, (const void *)args->pixels);
    import_call.destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    RB_GC_GUARD(pixel);

    return (VALUE)new_image;
}


/**
 * Creates an Image from the supplied pixel data. The pixel data must be in scanline order,
 * top-to-bottom. The pixel data is an array of either all Fixed or all Float elements. If Fixed,
 * the elements must be in the range [0..QuantumRange]. If Float, the elements must be normalized
 * [0..1]. The "map" argument reflects the expected ordering of the pixel array. It can be any
 * combination or order of R = red, G = green, B = blue, A = alpha, C = cyan, Y = yellow, M =
 * magenta, K = black, or I = intensity (for grayscale).
 *
 * The pixel array must have width X height X strlen(map) elements.
 *
 * @param width_arg [Numeric] The number of columns in the image
 * @param height_arg [Numeric] The number of rows in the image
 * @param map_arg [String] A string describing the expected ordering of the pixel array.
 *   It can be any combination or order of R = red, G = green, B = blue, A = alpha, C = cyan, Y =
 *   yellow, M = magenta, K = black, or I = intensity (for grayscale).
 * @param pixels_arg [Array<Integer>, Array<Float>] The pixel data in the array must be stored in scanline order,
 *   left-to-right and top-to-bottom. The elements in the array must be either all Integers or all
 *   Floats. If the elements are Integers, the Integers must be in the range [0..QuantumRange]. If
 *   the elements are Floats, they must be in the range [0..1].
 * @return [Magick::Image] a new image
 */
VALUE
Image_constitute(VALUE klass ATTRIBUTE_UNUSED, VALUE width_arg, VALUE height_arg,
                 VALUE map_arg, VALUE pixels_arg)
{
    Image *new_image;
    VALUE pixel0;
    long npixels;
    size_t width, height, map_l, count;
    char *map;
    void *pixels;
    PixelBufferStack stack;
    VALUE buffer, pixel_class;
    StorageType stg_type;

    // rb_Array converts objects that are not Arrays to Arrays if possible,
    // and raises TypeError if it can't.
    pixels_arg = rb_Array(pixels_arg);

    if (NUM2LONG(width_arg) <= 0 || NUM2LONG(height_arg) <= 0)
    {
        rb_raise(rb_eArgError, "width and height must be greater than zero");
    }

    width = NUM2LONG(width_arg);
    height = NUM2LONG(height_arg);
    map_arg = rb_str_new_frozen(StringValue(map_arg));
    map = rm_str2cstr(&map_arg, &map_l);
    if (map_l == 0)
    {
        rb_raise(rb_eArgError, "map must not be empty");
    }

    count = pixel_buffer_count(width, height, map_l);
    if ((size_t)RARRAY_LEN(pixels_arg) != count)
    {
        rb_raise(rb_eArgError, "wrong number of array elements (%ld for %" RMIuSIZE ")",
                 RARRAY_LEN(pixels_arg), count);
    }
    npixels = (long)count;

    // Inspect the first element in the pixels array to determine the expected
    // type of all the elements.
    pixel0 = rb_ary_entry(pixels_arg, 0);
    if (rb_obj_is_kind_of(pixel0, rb_cFloat) == Qtrue)
    {
        stg_type = DoublePixel;
        pixel_class = rb_cFloat;
    }
    else if (rb_obj_is_kind_of(pixel0, rb_cInteger) == Qtrue)
    {
        stg_type = QuantumPixel;
        pixel_class = rb_cInteger;
    }
    else
    {
        rb_raise(rb_eTypeError, "element 0 in pixel array is %s, must be numeric",
                 rb_class2name(CLASS_OF(pixel0)));
    }

    buffer = pixel_buffer_new(npixels, stg_type, &stack, &pixels);

    Constitute_Args args = { pixels_arg, pixel0, pixel_class, npixels, width, height, map, stg_type, pixels };
    new_image = (Image *)rb_ensure(constitute_image, (VALUE)&args, pixel_buffer_release, buffer);

    RB_GC_GUARD(buffer);
    RB_GC_GUARD(pixels_arg);
    RB_GC_GUARD(pixel0);
    RB_GC_GUARD(pixel_class);
    RB_GC_GUARD(map_arg);

    return rm_image_new(new_image);
}

/**
 * Enhance the intensity differences between the lighter and darker elements of the image.
 *
 * @overload contrast(sharpen = false)
 *   @param sharpen [Boolean] If sharpen is true, the contrast is increased, otherwise it is
 *     reduced.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_contrast(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickBooleanType sharpen = MagickFalse;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    if (argc > 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
    }
    else if (argc == 1)
    {
        sharpen = (MagickBooleanType)RTEST(argv[0]);
    }

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ContrastImage, new_image, sharpen, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, ContrastImage, new_image, sharpen);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Convert percentages to #pixels. If the white-point (2nd) argument is not
 * supplied set it to #pixels - black-point.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - No return value: modifies black_point and white_point directly.
 *
 * @param image the image
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param black_point pointer to the black point
 * @param white_point pointer to the white point
 */
static void
get_black_white_point(Image *image, int argc, VALUE *argv, double *black_point, double *white_point)
{
    double pixels;

    pixels = (double) (image->columns * image->rows);

    switch (argc)
    {
        case 2:
            if (rm_check_num2dbl(argv[0]))
            {
                *black_point = NUM2DBL(argv[0]);
            }
            else
            {
                *black_point = pixels * rm_str_to_pct(argv[0], true);
            }
            if (rm_check_num2dbl(argv[1]))
            {
                *white_point = NUM2DBL(argv[1]);
            }
            else
            {
                *white_point = pixels * rm_str_to_pct(argv[1], true);
            }
            break;

        case 1:
            if (rm_check_num2dbl(argv[0]))
            {
                *black_point = NUM2DBL(argv[0]);
            }
            else
            {
                *black_point = pixels * rm_str_to_pct(argv[0], true);
            }
            *white_point = pixels - *black_point;
            break;

        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    return;
}


/**
 * This method is a simple image enhancement technique that attempts to improve the contrast in an
 * image by `stretching' the range of intensity values it contains to span a desired range of
 * values.  It differs from the more sophisticated histogram equalization in that it can only apply
 * a linear scaling function to the image pixel values.
 *
 * @overload contrast_stretch_channel(black_point, white_point = pixels - black_point, channel = Magick::AllChannels)
 *   @param black_point [Numeric, String] black out at most this many pixels. Specify an absolute
 *     number of pixels as a numeric value, or a percentage as a string in the form 'NN%'.
 *   @param white_point [Numeric, String] the white point, as a number of pixels counted from the
 *     darkest. The pixels above it are burned. Specify an absolute number of pixels as a numeric
 *     value, or a percentage as a string in the form 'NN%'. To burn at most N pixels, pass
 *     `columns * rows - N`. This argument is optional. If not specified the default is
 *     `(columns * rows) - black_point`.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload contrast_stretch_channel(black_point, white_point = pixels - black_point, *channels)
 *   @param black_point [Numeric, String] black out at most this many pixels. Specify an absolute
 *     number of pixels as a numeric value, or a percentage as a string in the form 'NN%'.
 *   @param white_point [Numeric, String] the white point, as a number of pixels counted from the
 *     darkest. The pixels above it are burned. Specify an absolute number of pixels as a numeric
 *     value, or a percentage as a string in the form 'NN%'. To burn at most N pixels, pass
 *     `columns * rows - N`. This argument is optional. If not specified the default is all pixels -
 *     black_point pixels.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_contrast_stretch_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    double black_point, white_point;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 2)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    get_black_white_point(image, argc, argv, &black_point, &white_point);
    image = rm_check_readable(self);

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, ContrastStretchImage, new_image, black_point, white_point, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, ContrastStretchImageChannel, new_image, channels, black_point, white_point);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}

/**
 * Apply a user supplied kernel to the image according to the given morphology method.
 *
 * @param method_v [Magick::MorphologyMethod] the morphology method
 * @param iterations [Numeric] apply the operation this many times (or no change).
 *   A value of -1 means loop until no change found.
 *   How this is applied may depend on the morphology method.
 *   Typically this is a value of 1.
 * @param kernel_v [Magick::KernelInfo] morphology kernel to apply
 * @return [Magick::Image] a new image
 */

VALUE
Image_morphology(VALUE self, VALUE method_v, VALUE iterations, VALUE kernel_v)
{
    static VALUE default_channels_const = 0;

    if(!default_channels_const)
    {
        default_channels_const = rb_const_get(Module_Magick, rb_intern("DefaultChannels"));
    }

    return Image_morphology_channel(self, default_channels_const, method_v, iterations, kernel_v);
}

/**
 * Apply a user supplied kernel to the image channel according to the given morphology method.
 *
 * @param channel_v [Magick::ChannelType] a channel type
 * @param method_v [Magick::MorphologyMethod] the morphology method
 * @param iterations_v [Numeric] apply the operation this many times (or no change).
 *   A value of -1 means loop until no change found.
 *   How this is applied may depend on the morphology method.
 *   Typically this is a value of 1.
 * @param kernel_v [Magick::KernelInfo] morphology kernel to apply
 * @return [Magick::Image] a new image
 */

VALUE
Image_morphology_channel(VALUE self, VALUE channel_v, VALUE method_v, VALUE iterations_v, VALUE kernel_v)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    MorphologyMethod method;
    ChannelType channel;
    KernelInfo *kernel;
    ssize_t iterations = NUM2LONG(iterations_v);;

    image = rm_check_readable(self);

    VALUE_TO_ENUM(method_v, method, MorphologyMethod);
    VALUE_TO_ENUM(channel_v, channel, ChannelType);

    if (TYPE(kernel_v) == T_STRING)
    {
        kernel_v = rb_class_new_instance(1, &kernel_v, Class_KernelInfo);
    }

    if (!rb_obj_is_kind_of(kernel_v, Class_KernelInfo))
    {
        rb_raise(rb_eArgError, "expected String or Magick::KernelInfo");
    }

    kernel = rm_check_kernel_info(kernel_v);
    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channel);
    DECLARE_GVL_CALL(call, MorphologyImage, masked, method, iterations, kernel, exception);
    new_image = call.read(self).destroy(masked).read(kernel_v).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, MorphologyImageChannel, image, channel, method, iterations, kernel, exception);
    new_image = call.read(self).read(kernel_v).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(kernel_v);

    return rm_image_new(new_image);
}

#if defined(IMAGEMAGICK_7)
// TODO: Move this to KernelInfo class as a constructor?
KernelInfo*
convolve_create_kernel_info(unsigned int order, const double *values)
{
    unsigned int x;
    KernelInfo *kernel;
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();
    kernel = AcquireKernelInfo((const char *) NULL, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
    if (!kernel)
    {
        rb_raise(rb_eNoMemError, "not enough memory to initialize KernelInfo");
    }

    kernel->width = order;
    kernel->height = order;
    kernel->x = (ssize_t)(order - 1) / 2;
    kernel->y = (ssize_t)(order - 1) / 2;
    kernel->values = (MagickRealType *) AcquireAlignedMemory(order, order*sizeof(*kernel->values));
    if (!kernel->values)
    {
        DestroyKernelInfo(kernel);
        rb_raise(rb_eNoMemError, "not enough memory to initialize KernelInfo values");
    }

    for (x = 0; x < order*order; x++)
    {
        kernel->values[x] = values[x];
    }

    return kernel;
}
#endif

/**
 * Apply a custom convolution kernel to the image.
 *
 * @param order_arg [Numeric] the number of rows and columns in the kernel
 * @param kernel_arg [Array<Float>] An `order*order` matrix of {Float} values.
 * @return [Magick::Image] a new image
 */
VALUE
Image_convolve(VALUE self, VALUE order_arg, VALUE kernel_arg)
{
    Image *image, *new_image;
    size_t order;
    VALUE values_buf;
    double *values;
    unsigned int x;
    ExceptionInfo *exception;
#if defined(IMAGEMAGICK_7)
    KernelInfo *kernel;
#else
    double *kernel;
#endif

    image = rm_check_readable(self);

    if (NUM2INT(order_arg) <= 0)
    {
        rb_raise(rb_eArgError, "order must be non-zero and positive");
    }

    order = NUM2INT(order_arg);
    kernel_arg = rb_Array(kernel_arg);
    rm_check_ary_len(kernel_arg, (long)(order*order));

    // Convert the kernel array argument to an array of doubles
    values = ALLOCV_N(double, values_buf, order*order);
    for (x = 0; x < (unsigned)(order * order); x++)
    {
        VALUE element = rb_ary_entry(kernel_arg, (long)x);
        if (!rm_check_num2dbl(element))
        {
            rb_raise(rb_eTypeError, "type mismatch: %s given", rb_class2name(CLASS_OF(element)));
        }
        values[x] = NUM2DBL(element);
    }

    image = rm_check_readable(self);

#if defined(IMAGEMAGICK_7)
    kernel = convolve_create_kernel_info(order, values);
#else
    kernel = ALLOC_N(double, order*order);
    memcpy(kernel, values, order * order * sizeof(double));
#endif
    ALLOCV_END(values_buf);

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, ConvolveImage, image, kernel, exception);
    new_image = call.read(self).release(kernel).release(exception).run<Image *>();
    DestroyKernelInfo(kernel);
#else
    DECLARE_GVL_CALL(call, ConvolveImage, image, order, kernel, exception);
    new_image = call.read(self).free_buffer(kernel).release(exception).run<Image *>();
    xfree((void *)kernel);
#endif

    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Applies a custom convolution kernel to the specified channel or channels in the image.
 *
 * @overload convolve_channel(order, kernel, channel = Magick::AllChannels)
 *   @param order_arg [Numeric] the number of rows and columns in the kernel
 *   @param kernel_arg [Array<Float>] An `order*order` matrix of {Float} values.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload convolve_channel(order, kernel, *channels)
 *   @param order_arg [Numeric] the number of rows and columns in the kernel
 *   @param kernel_arg [Array<Float>] An `order*order` matrix of {Float} values.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_convolve_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    VALUE ary, values_buf;
    size_t order;
    double *values;
    unsigned int x;
    ChannelType channels;
    ExceptionInfo *exception;
#if defined(IMAGEMAGICK_7)
    KernelInfo *kernel;
#else
    double *kernel;
#endif

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    // There are 2 required arguments.
    if (argc > 2)
    {
        raise_ChannelType_error(argv[argc-1]);
    }
    if (argc != 2)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or more)", argc);
    }

    if (NUM2INT(argv[0]) <= 0)
    {
        rb_raise(rb_eArgError, "order must be non-zero and positive");
    }

    order = NUM2INT(argv[0]);
    ary = rb_Array(argv[1]);
    rm_check_ary_len(ary, (long)(order*order));

    // Convert the kernel array argument to an array of doubles
    values = ALLOCV_N(double, values_buf, order*order);
    for (x = 0; x < (unsigned)(order * order); x++)
    {
        VALUE element = rb_ary_entry(ary, (long)x);
        if (!rm_check_num2dbl(element))
        {
            rb_raise(rb_eTypeError, "type mismatch: %s given", rb_class2name(CLASS_OF(element)));
        }
        values[x] = NUM2DBL(element);
    }

    image = rm_check_readable(self);

#if defined(IMAGEMAGICK_7)
    kernel = convolve_create_kernel_info(order, values);
#else
    kernel = ALLOC_N(double, (long)(order*order));
    memcpy(kernel, values, order * order * sizeof(double));
#endif
    ALLOCV_END(values_buf);

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE_RELEASING(masked, image, channels, destroy_kernel_info, kernel);
    DECLARE_GVL_CALL(call, ConvolveImage, masked, kernel, exception);
    new_image = call.read(self).destroy(masked).release(kernel).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
    DestroyKernelInfo(kernel);
#else
    DECLARE_GVL_CALL(call, ConvolveImageChannel, image, channels, order, kernel, exception);
    new_image = call.read(self).free_buffer(kernel).release(exception).run<Image *>();
    xfree((void *)kernel);
#endif

    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(ary);

    return rm_image_new(new_image);
}



/**
 * Alias for {Magick::Image#dup}.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_copy(VALUE self)
{
    return rb_funcall(self, rm_ID_dup, 0);
}

/**
 * Raise if the Image object is frozen or in use by another fiber.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Image object
 * @return nil
 */
static VALUE
check_replaceable(VALUE self)
{
    rb_check_frozen(self);
    rm_gvl_check_writable(self);
    return Qnil;
}


/**
 * Call own_pixel_cache from rb_protect.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return nil
 */
static VALUE
own_pixel_cache_protected(VALUE image)
{
    own_pixel_cache((Image *)image);
    return Qnil;
}


/**
 * Store an image in the Image object and destroy the one it held, as
 * Image#destroy! does. If the object is frozen or in use, or the new image
 * cannot get a pixel cache of its own, destroy the new image instead and
 * raise.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Image object
 * @param image the new image
 */
static void
replace_image(VALUE self, Image *image)
{
    MagickImage *magick_image;
    Image *old_image;
    int state = 0;

    rb_protect(check_replaceable, self, &state);
    if (!state)
    {
        // Before the swap, as a copy that shares the cache of the old image
        // needs a new cache, and failing after the swap would leak the old one.
        rb_protect(own_pixel_cache_protected, (VALUE)image, &state);
    }
    if (state)
    {
        DestroyImage(image);
        rb_jump_tag(state);
    }

    TypedData_Get_Struct(self, MagickImage, &rm_image_data_type, magick_image);
    old_image = magick_image->image;
    magick_image->image = image;
    rm_image_destroy(old_image);
}


#if defined(IMAGEMAGICK_7)
static VALUE
check_frozen_image(VALUE self)
{
    return (VALUE)rm_check_frozen(self);
}


/**
 * Set or remove a mask of the image, like SetImageMask, but keep the values of
 * the mask within 0 to QuantumRange.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - With HDRI, a mask value outside the range, as a resize can leave, would
 *     blend the image past its own colors. The clamp comes after SetImageMask,
 *     as clamping the channels of the mask would change its intensity.
 *
 * @param image the image
 * @param type WritePixelMask or CompositePixelMask
 * @param mask the mask, or NULL to remove the mask
 * @param exception the exception
 * @return MagickTrue if successful
 */
static MagickBooleanType
set_clamped_mask(Image *image, const PixelMask type, const Image *mask, ExceptionInfo *exception)
{
    MagickBooleanType okay = SetImageMask(image, type, mask, exception);

#if defined(MAGICKCORE_HDRI_SUPPORT)
    if (okay && mask)
    {
        Image *values = GetImageMask(image, type, exception);
        if (!values)
        {
            return MagickFalse;
        }
        okay = ClampImage(values, exception);
        if (okay)
        {
            values->intensity = AveragePixelIntensityMethod;
            // SetImageMask of 7.1.2-22 does not reset this, and would blend
            // the pixels of the image with the mask it has now.
            image->mask_trait = UndefinedPixelTrait;
            okay = SetImageMask(image, type, values, exception);
        }
        DestroyImage(values);
    }
#endif

    return okay;
}

DEFINE_GVL_STUB4(set_clamped_mask, Image *, const PixelMask, const Image *, ExceptionInfo *);


/**
 * Set or remove a mask of the image on a copy, and replace the image with the
 * copy when that succeeds. A failed SetImageMask can leave the image it
 * changes with a pixel cache too small for its channels or without its mask.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Image object
 * @param type WritePixelMask or CompositePixelMask
 * @param mask the Image object the mask comes from, or Qnil
 * @param mask_image the mask, or NULL to remove the mask
 * @param temp an image that the caller made for the mask, or NULL. This
 *   function destroys it.
 */
static void
set_pixel_mask(VALUE self, PixelMask type, VALUE mask, const Image *mask_image, Image *temp)
{
    Image *image, *new_image;
    MagickBooleanType okay;
    ExceptionInfo *exception;
    const ChannelType channel = type == WritePixelMask ? WriteMaskChannel : CompositeMaskChannel;
    const ChannelType other_channel = type == WritePixelMask ? CompositeMaskChannel : WriteMaskChannel;
    const char *failed_call = "SetImageMask";
    int state = 0;

    // The image may have been frozen while the caller made temp.
    image = (Image *)rb_protect(check_frozen_image, self, &state);
    if (state)
    {
        DestroyImageList(temp);
        rb_jump_tag(state);
    }
    // Without the channel there is nothing to remove, and the copy would cost a
    // copy of the pixels.
    if (!mask_image && !(image->channels & channel))
    {
        DestroyImageList(temp);
        return;
    }

    exception = AcquireExceptionInfo();
    // Not detached, so the copy keeps the blob and the file size in it. Its
    // links to other images are cut, as in shallow_clone.
    DECLARE_GVL_CALL(clone_call, CloneImage, image, 0, 0, MagickFalse, exception);
    clone_call.update(self).keep_thread().destroy(temp).release(exception);
    if (mask != Qnil)
    {
        clone_call.read(mask);
    }
    new_image = clone_call.run<Image *>();
    if (new_image)
    {
        new_image->next = NULL;
        new_image->previous = NULL;
    }
    if (!new_image || exception->severity >= ErrorException)
    {
        DestroyImageList(temp);
        rm_check_exception(exception, new_image, DestroyOnError);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

    if (!mask_image && (new_image->channels & other_channel))
    {
        // SetImageMask would remove the composite mask with the write mask, and
        // stop applying the write mask without the composite mask, so only the
        // channel goes. mask_trait stays, and setting the class syncs the cache.
        new_image->channels = (ChannelType)(new_image->channels & ~channel);
        DECLARE_GVL_CALL(sync_call, SetImageStorageClass, new_image, new_image->storage_class, exception);
        okay = sync_call.update(self).destroy(new_image).release(exception).run<MagickBooleanType>();
        failed_call = "SetImageStorageClass";
    }
    else
    {
        DECLARE_GVL_CALL(mask_call, set_clamped_mask, new_image, type, mask_image, exception);
        mask_call.update(self).destroy(new_image).destroy(temp).release(exception);
        if (mask != Qnil)
        {
            mask_call.read(mask);
        }
        okay = mask_call.run<MagickBooleanType>();
    }
    DestroyImageList(temp);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
    if (!okay)
    {
        DestroyImage(new_image);
        rb_raise(rb_eRuntimeError, "%s failed.", failed_call);
    }
    replace_image(self, new_image);
}
#endif


/**
 * Initialize copy, clone, dup.
 *
 * @param orig [Magick::Image] the source image
 * @return [Magick::Image] self
 * @see Image#copy
 * @see Image#clone
 * @see Image#dup
 */
VALUE
Image_init_copy(VALUE copy, VALUE orig)
{
    Image *image, *new_image;

    image = rm_check_readable(orig);
    new_image = rm_copy_image(image, orig);
    replace_image(copy, new_image);

    return copy;
}


/**
 * Extract a region of the image defined by width, height, x, y.
 *
 * @overload crop(x, y, width, height, reset = false)
 *   @param x [Numeric] x position of start of region, relative to the page
 *   @param y [Numeric] y position of start of region, relative to the page
 *   @param width [Numeric] width of region
 *   @param height [Numeric] height of region
 *   @param reset [Boolean] true if reset the cropped image page canvas and position
 *
 * @overload crop(gravity, width, height, reset = false)
 *   @param gravity [Magick::GravityType] the gravity type
 *   @param width [Numeric] width of region
 *   @param height [Numeric] height of region
 *   @param reset [Boolean] true if reset the cropped image page canvas and position

 * @overload crop(gravity, x, y, width, height, reset = false)
 *   @param gravity [Magick::GravityType] the gravity type
 *   @param x [Numeric] x position of start of region
 *   @param y [Numeric] y position of start of region
 *   @param width [Numeric] width of region
 *   @param height [Numeric] height of region
 *   @param reset [Boolean] true if reset the cropped image page canvas and position
 *
 * @return [Magick::Image] a new image
 * @see Image#crop!
 */
VALUE
Image_crop(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return cropper(False, argc, argv, self);
}


/**
 * Extract a region of the image defined by width, height, x, y.
 * In-place form of {Image#crop}.
 *
 * @overload crop!(x, y, width, height, reset = false)
 *   @param x [Numeric] x position of start of region, relative to the page
 *   @param y [Numeric] y position of start of region, relative to the page
 *   @param width [Numeric] width of region
 *   @param height [Numeric] height of region
 *   @param reset [Boolean] true if reset the cropped image page canvas and position
 *
 * @overload crop!(gravity, width, height, reset = false)
 *   @param gravity [Magick::GravityType] the gravity type
 *   @param width [Numeric] width of region
 *   @param height [Numeric] height of region
 *   @param reset [Boolean] true if reset the cropped image page canvas and position

 * @overload crop!(gravity, x, y, width, height, reset = false)
 *   @param gravity [Magick::GravityType] the gravity type
 *   @param x [Numeric] x position of start of region
 *   @param y [Numeric] y position of start of region
 *   @param width [Numeric] width of region
 *   @param height [Numeric] height of region
 *   @param reset [Boolean] true if reset the cropped image page canvas and position
 *
 * @return [Magick::Image] a new image
 * @see Image#crop!
 */
VALUE
Image_crop_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return cropper(True, argc, argv, self);
}


/**
 * Displaces the colormap by a given number of positions.
 * If you cycle the colormap a number of times you can produce a psychedelic effect.
 *
 * The returned image is always a PseudoClass image, regardless of the type of the original image.
 *
 * @param amount [Numeric] amount to cycle the colormap
 * @return [Magick::Image] a new image
 */
VALUE
Image_cycle_colormap(VALUE self, VALUE amount)
{
    Image *image, *new_image;
    int amt;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    amt = NUM2INT(amount);

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, CycleColormapImage, new_image, amt, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, CycleColormapImage, new_image, amt);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Get the vertical and horizontal resolution in pixels of the image.
 * The default is "0x0".
 *
 * @return [String] a string of geometry in the form "XresxYres"
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Image_density(VALUE self)
{
    Image *image;
    char density[128];

    image = rm_check_readable(self);

#if defined(IMAGEMAGICK_7)
    snprintf(density, sizeof(density), "%gx%g", image->resolution.x, image->resolution.y);
#else
    snprintf(density, sizeof(density), "%gx%g", image->x_resolution, image->y_resolution);
#endif
    return rb_str_new2(density);
}


/**
 * Set the vertical and horizontal resolution in pixels of the image.
 *
 * - The density is a string of the form "XresxYres" or simply "Xres".
 * - If the y resolution is not specified, set it equal to the x resolution.
 * - This is equivalent to PerlMagick's handling of density.
 * - The density can also be a Geometry object. The width attribute is used for the x
 *   resolution. The height attribute is used for the y resolution.  If the height attribute is
 *   missing, the width attribute is used for both.
 *
 * @param density_arg [Magick::Geometry, String] The density String or Geometry
 * @return [Magick::Geometry, String] the given value
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Image_density_eq(VALUE self, VALUE density_arg)
{
    Image *image;
    char *density;
    VALUE x_val, y_val;
    int count;
    double x_res, y_res;

    rm_check_frozen(self);

    // Get the Class ID for the Geometry class.
    if (!Class_Geometry)
    {
        Class_Geometry = rb_const_get(Module_Magick, rm_ID_Geometry);
    }

    // Geometry object. Width and height attributes are always positive.
    if (RTEST(rb_obj_is_kind_of(density_arg, Class_Geometry)))
    {
        x_val = rb_funcall(density_arg, rm_ID_width, 0);
        x_res = NUM2DBL(x_val);
        y_val = rb_funcall(density_arg, rm_ID_height, 0);
        y_res = NUM2DBL(y_val);
        if (x_res == 0.0)
        {
            rb_raise(rb_eArgError, "invalid x resolution: %f", x_res);
        }
        image = rm_check_frozen(self);
#if defined(IMAGEMAGICK_7)
        image->resolution.y = y_res != 0.0 ? y_res : x_res;
        image->resolution.x = x_res;
#else
        image->y_resolution = y_res != 0.0 ? y_res : x_res;
        image->x_resolution = x_res;
#endif
    }

    // Convert the argument to a string
    else
    {
        density = StringValueCStr(density_arg);
        if (!IsGeometry(density))
        {
            rb_raise(rb_eArgError, "invalid density geometry %s", density);
        }

        image = rm_check_frozen(self);
#if defined(IMAGEMAGICK_7)
        count = sscanf(density, "%lfx%lf", &image->resolution.x, &image->resolution.y);
#else
        count = sscanf(density, "%lfx%lf", &image->x_resolution, &image->y_resolution);
#endif
        if (count < 2)
        {
#if defined(IMAGEMAGICK_7)
            image->resolution.y = image->resolution.x;
#else
            image->y_resolution = image->x_resolution;
#endif
        }

    }

    RB_GC_GUARD(x_val);
    RB_GC_GUARD(y_val);

    return density_arg;
}


/**
 * Decipher an enciphered image.
 *
 * @param passphrase [String] The passphrase used to encipher the image.
 * @return [Magick::Image] a new deciphered image
 */
VALUE
Image_decipher(VALUE self, VALUE passphrase)
{
    Image *image, *new_image;
    char *pf;
    ExceptionInfo *exception;
    MagickBooleanType okay;

    image = rm_check_readable(self);
    passphrase = rb_str_new_frozen(StringValue(passphrase));
    pf = StringValueCStr(passphrase);      // ensure passphrase is a string
    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, DecipherImage, new_image, pf, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    rm_check_exception(exception, new_image, DestroyOnError);
    if (!okay)
    {
        DestroyImage(new_image);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eRuntimeError, "DecipherImage failed for unknown reason.");
    }

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(passphrase);

    return rm_image_new(new_image);
}


/**
 * Return the value of an artifact set by {Magick::Image#define} or by
 * {Magick::Image::Info#define}.
 *
 * @param artifact [String] the artifact to look up
 * @return [String, nil] the value, or nil if the artifact is not set
 * @see Magick::Image#define
 */
VALUE
Image_artifact(VALUE self, VALUE artifact)
{
    Image *image;
    char *key;
    const char *value;

    image = rm_check_readable(self);
    artifact = rb_String(artifact);
    key = StringValueCStr(artifact);
    image = rm_check_readable(self);
    value = GetImageArtifact(image, key);

    return value ? rb_str_new2(value) : Qnil;
}


/**
 * Associates makes a copy of the given string arguments and
 * inserts it into the artifact tree.
 *
 * - Normally a script should never call this method. Any calls to
 *   SetImageArtifact will be part of the methods in which they're needed.
 * - If value is nil, the artifact will be removed
 *
 * @param artifact [String] the artifact to set
 * @param value [String, nil] the value to which to set the artifact
 * @return [String, nil] the given `value`
 */
VALUE
Image_define(VALUE self, VALUE artifact, VALUE value)
{
    Image *image;
    char *key, *val;
    MagickBooleanType status;

    image = rm_check_frozen(self);
    artifact = rb_str_new_frozen(rb_String(artifact));
    key = StringValueCStr(artifact);

    if (value == Qnil)
    {
        image = rm_check_frozen(self);
        DeleteImageArtifact(image, key);
    }
    else
    {
        value = rb_String(value);
        val = StringValueCStr(value);
        image = rm_check_frozen(self);
        status = SetImageArtifact(image, key, val);
        if (!status)
        {
            rb_raise(rb_eNoMemError, "not enough memory to continue");
        }
    }

    RB_GC_GUARD(artifact);

    return value;
}


/**
 * Get the Number of ticks which must expire before displaying the next image in an animated
 * sequence. The default number of ticks is 0. By default there are 100 ticks per second but this
 * number can be changed via the ticks_per_second attribute.
 *
 * @return [Integer] The current delay value.
 */
VALUE
Image_delay(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(delay, ulong);
}

/**
 * Set the Number of ticks which must expire before displaying the next image in an animated
 * sequence.
 *
 * @param val [Numeric] the delay value
 * @return [Numeric] the given value
 */
VALUE
Image_delay_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(delay, ulong);
}


/**
 * Delete the image composite mask.
 *
 * @return [Magick::Image] self
 * @see Image#add_compose_mask
 */
VALUE
Image_delete_compose_mask(VALUE self)
{
#if defined(IMAGEMAGICK_7)
    set_pixel_mask(self, CompositePixelMask, Qnil, NULL, NULL);
#else
    Image *image = rm_check_frozen(self);

    DECLARE_GVL_CALL(call, SetImageMask, image, NULL);
    call.update(self).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    return self;
}


/**
 * Deletes the specified profile.
 *
 * @param name [String] The profile name, "IPTC" or "ICC" for example.
 *   Specify "*" to delete all the profiles in the image.
 * @return [Magick::Image] self
 * @see Image#add_profile
 */
VALUE
Image_delete_profile(VALUE self, VALUE name)
{
    Image *image = rm_check_frozen(self);
    char *profile_name;

    name = rb_str_new_frozen(StringValue(name));
    profile_name = StringValueCStr(name);
    image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, ProfileImage, image, profile_name, NULL, 0, exception);
    call.update(self).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, ProfileImage, image, profile_name, NULL, 0, MagickTrue);
    call.update(self).run<void>();
#endif

    RB_GC_GUARD(name);

    return self;
}


/**
 * Return the number of bits per channel needed to represent the pixels without loss.
 *
 * - If all pixels have lower-order bytes equal to higher-order bytes, the depth will be reported as
 *   8 even if the depth field in the Image structure says 16.
 *
 * @return [Integer] the depth
 */
VALUE
Image_depth(VALUE self)
{
    Image *image;
    size_t depth = 0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, GetImageDepth, image, exception);
    depth = call.read(self).release(exception).run<size_t>();
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    return INT2FIX(depth);
}


/**
 * Set the background color of an image to the average color of its border.
 * DeskewImage does this only when it crops the image itself.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param width the width of the border in pixels
 * @param exception the exception info
 */
static void
set_border_background_color(Image *image, unsigned long width, ExceptionInfo *exception)
{
    ssize_t offset = (ssize_t)width;
    double red = 0.0, green = 0.0, blue = 0.0, alpha = 0.0, count = 0.0;

    for (ssize_t y = 0; y < (ssize_t)image->rows; y++)
    {
        bool inner_row = y >= offset && y < (ssize_t)image->rows - offset;
#if defined(IMAGEMAGICK_7)
        const Quantum *p = GetVirtualPixels(image, 0, y, image->columns, 1, exception);
#else
        const PixelPacket *p = GetVirtualPixels(image, 0, y, image->columns, 1, exception);
#endif
        if (!p)
        {
            return;
        }
        for (ssize_t x = 0; x < (ssize_t)image->columns; x++)
        {
            if (!inner_row || x < offset || x >= (ssize_t)image->columns - offset)
            {
#if defined(IMAGEMAGICK_7)
                red += QuantumScale * GetPixelRed(image, p);
                green += QuantumScale * GetPixelGreen(image, p);
                blue += QuantumScale * GetPixelBlue(image, p);
                alpha += QuantumScale * GetPixelAlpha(image, p);
#else
                red += QuantumScale * GetPixelRed(p);
                green += QuantumScale * GetPixelGreen(p);
                blue += QuantumScale * GetPixelBlue(p);
                alpha += QuantumScale * GetPixelOpacity(p);
#endif
                count++;
            }
#if defined(IMAGEMAGICK_7)
            p += GetPixelChannels(image);
#else
            p++;
#endif
        }
    }
    if (count == 0.0)
    {
        return;
    }

    image->background_color.red = ClampToQuantum(QuantumRange * red / count);
    image->background_color.green = ClampToQuantum(QuantumRange * green / count);
    image->background_color.blue = ClampToQuantum(QuantumRange * blue / count);
#if defined(IMAGEMAGICK_7)
    image->background_color.alpha = ClampToQuantum(QuantumRange * alpha / count);
#else
    image->background_color.opacity = ClampToQuantum(QuantumRange * alpha / count);
#endif
}


/**
 * Straighten an image, and crop it to its contents if auto_crop is true. DeskewImage can crop too,
 * but it takes the box, which is relative to the pixels, as one relative to the page.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image, with "deskew:auto-crop" set to "false"
 * @param threshold the threshold
 * @param auto_crop whether to crop the image
 * @param width the width in pixels of the border to take the background color from, or 0
 * @param exception the exception info
 * @return a new image, or NULL
 */
static Image *
deskew_image(Image *image, const double threshold, const bool auto_crop, const unsigned long width,
             ExceptionInfo *exception)
{
    Image *deskewed, *median, *cropped = NULL;

    if (width > 0)
    {
        set_border_background_color(image, width, exception);
        if (exception->severity >= ErrorException)
        {
            return NULL;
        }
    }

    deskewed = DeskewImage(image, threshold, exception);
    if (!auto_crop || !deskewed)
    {
        return deskewed;
    }

    median = StatisticImage(deskewed, MedianStatistic, 3, 3, exception);
    if (median)
    {
        RectangleInfo box = GetImageBoundingBox(median, exception);
        DestroyImage(median);

        if (box.width == 0 || box.height == 0 ||
                box.x >= (ssize_t)deskewed->columns || box.y >= (ssize_t)deskewed->rows)
        {
            // There is no content. CropImage returns a transparent pixel for a box out of the image.
            deskewed->page.x = deskewed->page.y = 0;
            box.x = (ssize_t)deskewed->columns + 1;
        }
        box.x += deskewed->page.x;
        box.y += deskewed->page.y;
        cropped = CropImage(deskewed, &box, exception);
    }
    DestroyImage(deskewed);

    return cropped;
}

DEFINE_GVL_STUB5(deskew_image, Image *, const double, const bool, const unsigned long, ExceptionInfo *);


/**
 * Straightens an image. A threshold of 40% works for most images.
 *
 * @overload deskew(threshold = 0.40)
 *   The image is auto-cropped only if its "deskew:auto-crop" artifact is "true", "yes", "on" or "1".
 *   @param threshold [Numeric, String] A percentage of QuantumRange. Either a Float between 0 and 1.0,
 *     inclusive, or a string in the form "NN%" where NN is between 0 and 100.
 *
 * @overload deskew(threshold, auto_crop_width)
 *   @param threshold [Numeric, String] A percentage of QuantumRange. Either a Float between 0 and 1.0,
 *     inclusive, or a string in the form "NN%" where NN is between 0 and 100.
 *   @param auto_crop_width [Numeric, Boolean, nil] Specify a value for this argument to cause the deskewed
 *     image to be auto-cropped. A number is the pixel width of the border whose average color is used as
 *     the background (e.g. 40). With true, the image's background color is used. With false or nil, the
 *     image is not cropped.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_deskew(int argc, VALUE *argv, VALUE self)
{
    Image *image, *clone, *new_image;
    double threshold = 40.0 * QuantumRange / 100.0;
    bool auto_crop = false;
    unsigned long width = 0;
    const char *artifact;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 2:
            if (argv[1] == Qtrue)
            {
                auto_crop = true;
            }
            else if (RTEST(argv[1]))
            {
                width = NUM2ULONG(argv[1]);
                auto_crop = true;
            }
        case 1:
            threshold = rm_percentage(argv[0], 1.0) * QuantumRange;
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
            break;
    }

    image = rm_check_readable(self);
    artifact = GetImageArtifact(image, "deskew:auto-crop");
    if (argc < 2 && IsStringTrue(artifact))
    {
        auto_crop = true;
        // "1" is also the width of the border in DeskewImage.
        width = strcmp(artifact, "1") == 0 ? 1 : 0;
    }

    exception = AcquireExceptionInfo();
    clone = shallow_clone(image, exception);
    // Deleting it is not enough, since the options that the image was created with can have it too.
    if (!SetImageArtifact(clone, "deskew:auto-crop", "false"))
    {
        DestroyImage(clone);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    DECLARE_GVL_CALL(call, deskew_image, clone, threshold, auto_crop, width, exception);
    new_image = call.read(self).destroy(clone).release(exception).run<Image *>();
    DestroyImage(clone);
    // Do this before a warning is written, since another thread can destroy the image then.
    if (new_image)
    {
        restore_artifact(new_image, image, "deskew:auto-crop");
    }
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Reduce the speckle noise in an image while preserving the edges of the original image.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_despeckle(VALUE self)
{
    Image *image, *new_image;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, DespeckleImage, image, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Free all the memory associated with an image.
 *
 * @return [Magick::Image] self
 */
VALUE
Image_destroy_bang(VALUE self)
{
    Image *image;

    rb_check_frozen(self);
    image = rm_image_get(self);
    if (image)
    {
        rm_gvl_check_writable(self);
    }
    rm_image_set(self, NULL);
    rm_image_destroy(image);
    return self;
}


/**
 * Return true if the image has been destroyed, false otherwise.
 *
 * @return [Boolean] true if destroyed, false otherwise
 */
VALUE
Image_destroyed_q(VALUE self)
{
    Image *image;

    image = rm_image_get(self);
    return image ? Qfalse : Qtrue;
}


/**
 * Check whether the pixels of an image can be read. A pinged image can have no pixels.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param exception the exception
 * @return true if the pixels can be read
 */
static bool
can_read_pixels(const Image *image, ExceptionInfo *exception)
{
    CacheView *view = AcquireVirtualCacheView(image, exception);
    bool readable = GetCacheViewVirtualPixels(view, 0, 0, 1, 1, exception) != NULL;
    DestroyCacheView(view);
    return readable;
}


#if defined(IMAGEMAGICK_7)
/**
 * Compute the distortion of two images.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param reference the image to compare with
 * @param metric the distortion metric
 * @param distortion the computed distortion
 * @param exception the exception
 * @return MagickFalse if the images cannot be compared
 */
static MagickBooleanType
image_distortion(Image *image, const Image *reference, const MetricType metric, double *distortion, ExceptionInfo *exception)
{
    // GetImageDistortion does not report unreadable pixels with
    // PerceptualHashErrorMetric, and MeanErrorPerPixelErrorMetric clears the
    // errors of the image.
    if (!can_read_pixels(image, exception) || !can_read_pixels(reference, exception))
    {
        return MagickFalse;
    }

    return GetImageDistortion(image, reference, metric, distortion, exception);
}

DEFINE_GVL_STUB5(image_distortion, Image *, const Image *, const MetricType, double *, ExceptionInfo *);
#else
/**
 * Store the errors of the comparison in the image.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param reference the image to compare with
 * @return MagickFalse if the images cannot be compared
 */
static MagickBooleanType
compare_errors(Image *image, const Image *reference)
{
    ErrorInfo error = image->error;

    // IsImagesEqual reports unreadable pixels as equal images.
    if (IsImagesEqual(image, reference) &&
        (!can_read_pixels(image, &image->exception) || !can_read_pixels(reference, &image->exception)))
    {
        image->error = error;
        return MagickFalse;
    }

    return MagickTrue;
}

DEFINE_GVL_STUB2(compare_errors, Image *, const Image *);
#endif


/**
 * Compares two images and computes statistics about their difference.
 *
 * @param other [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an imagelist,
 *   uses the current image.
 * @return [Array<Float>] An array of three {Float} values:
 *   - mean error per pixel
 *     - The mean error for any single pixel in the image.
 *   - normalized mean error
 *     - The normalized mean quantization error for any single pixel in the image. This distance measure
 *       is normalized to a range between 0 and 1. It is independent of the range of red, green, and
 *       blue values in the image.
 *   - normalized maximum error
 *     - The normalized maximum quantization error for any single pixel in the image. This distance
 *       measure is normalized to a range between 0 and 1. It is independent of the range of red,
 *       green, and blue values in your image.
 */
VALUE
Image_difference(VALUE self, VALUE other)
{
    Image *image, *target;
    Image *image2;
    double mean, nmean, nmax;
    bool frozen;
    MagickBooleanType okay;
    ExceptionInfo *exception;
#if defined(IMAGEMAGICK_7)
    double distortion;
#endif

    image = rm_check_readable(self);
    other = rm_cur_image(other);
    image2 = rm_check_readable(other);
    image = rm_check_readable(self);
    frozen = OBJ_FROZEN(self);

    // The comparison stores the errors in the image, and IM7 also stores the
    // distortion in a property. A frozen image may be shared with other
    // Ractors, so compare a copy of it that shares its pixels.
    exception = AcquireExceptionInfo();
    target = frozen ? shallow_clone(image, exception) : image;

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, image_distortion, target, image2, MeanErrorPerPixelErrorMetric, &distortion, exception);
#else
    if (frozen)
    {
        // CloneImage passes on what is left in the exception of the image.
        ClearMagickException(&target->exception);
    }
    DECLARE_GVL_CALL(call, compare_errors, target, image2);
#endif
    if (frozen)
    {
        call.read(self).destroy(target);
    }
    else
    {
        call.update(self);
    }
    okay = call.read(other).release(exception).run<MagickBooleanType>();
#if defined(IMAGEMAGICK_7)
    rm_check_exception(exception, target, frozen ? DestroyOnError : RetainOnError);
    DestroyExceptionInfo(exception);
#else
    DestroyExceptionInfo(exception);
    rm_check_image_exception(target, frozen ? DestroyOnError : RetainOnError);
#endif

    mean  = target->error.mean_error_per_pixel;
    nmean = target->error.normalized_mean_error;
    nmax  = target->error.normalized_maximum_error;
    if (frozen)
    {
        DestroyImage(target);
    }
    if (!okay)
    {
        rm_ensure_result(NULL);
    }

    return rb_ary_new3(3, rb_float_new(mean), rb_float_new(nmean), rb_float_new(nmax));
}


/**
 * Get image directory.
 *
 * @return [String, nil] the directory
 */
VALUE
Image_directory(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(directory, str);
}


/**
 * Uses displacement_map to move color from img to the output image.
 * This method corresponds to the -displace option of ImageMagick's composite command.
 *
 * @overload displace(displacement_map, x_amp, y_amp = x_amp, gravity = Magick::NorthWestGravity, x_offset = 0, y_offset = 0)
 *   @param displacement_map [Magick::Image, Magick::ImageList] The source image for the composite
 *     operation. Either an imagelist or an image. If an imagelist, uses the current image.
 *   @param x_amp [Numeric] The maximum displacement on the x-axis.
 *   @param y_amp [Numeric] The maximum displacement on the y-axis.
 *   @param gravity [Magick::GravityType] the gravity for offset. the offsets are measured from the
 *   NorthWest corner by default.
 *   @param x_offset [Numeric] The x-offset. It is measured from the right side of the target image
 *     with NorthEastGravity, EastGravity or SouthEastGravity, from the position that centers the
 *     displacement map with NorthGravity, SouthGravity or CenterGravity, and from the left side
 *     otherwise.
 *   @param y_offset [Numeric] The y-offset. It is measured from the bottom of the target image
 *     with SouthWestGravity, SouthGravity or SouthEastGravity, from the position that centers the
 *     displacement map with WestGravity, EastGravity or CenterGravity, and from the top otherwise.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_displace(int argc, VALUE *argv, VALUE self)
{
    VALUE composite_image, dmap;
    double x_amplitude = 0.0, y_amplitude = 0.0;
    long x_offset = 0L, y_offset = 0L;

    rm_check_readable(self);

    if (argc < 2)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 6)", argc);
    }

    dmap = rm_cur_image(argv[0]);
    rm_check_writable(dmap);

    if (argc > 3)
    {
        get_composite_offsets(argc-3, &argv[3], self, dmap, &x_offset, &y_offset);
        // There must be 3 arguments left
        argc = 3;
    }

    switch (argc)
    {
        case 3:
            y_amplitude = NUM2DBL(argv[2]);
            x_amplitude = NUM2DBL(argv[1]);
            break;
        case 2:
            x_amplitude = NUM2DBL(argv[1]);
            y_amplitude = x_amplitude;
            break;
    }

    composite_image = special_composite(self, dmap, x_amplitude, y_amplitude,
                                        x_offset, y_offset, DisplaceCompositeOp);

    RB_GC_GUARD(composite_image);
    RB_GC_GUARD(dmap);

    return composite_image;
}


/**
 * Compute columns * rows * map_length for a pixel buffer, raising RangeError if
 * it exceeds LONG_MAX.
 *
 * The product is used to size the buffer that ImageMagick fills based on the
 * (caller-supplied) columns and rows. If the multiplication wrapped around, the
 * buffer would be allocated too small and ImageMagick would write out of bounds.
 * The pixels come from or go to a Ruby Array or String, whose length is a long,
 * and some callers keep the count in one. long has 32 bits on Windows.
 *
 * No Ruby usage (internal function)
 *
 * @param columns the number of columns
 * @param rows the number of rows
 * @param map_length the number of channels per pixel (length of the map string)
 * @return columns * rows * map_length
 * @throw RangeError if the product exceeds LONG_MAX
 */
static size_t
pixel_buffer_count(size_t columns, size_t rows, size_t map_length)
{
    size_t pixels;

    if (columns != 0 && rows > (size_t)LONG_MAX / columns)
    {
        rb_raise(rb_eRangeError, "pixel buffer dimensions too large (%" RMIuSIZE "x%" RMIuSIZE ")", columns, rows);
    }
    pixels = columns * rows;
    if (map_length != 0 && pixels > (size_t)LONG_MAX / map_length)
    {
        rb_raise(rb_eRangeError, "pixel buffer dimensions too large (%" RMIuSIZE "x%" RMIuSIZE " map=%" RMIuSIZE ")",
                 columns, rows, map_length);
    }
    return pixels * map_length;
}


/**
 * Raise RangeError unless the rectangle lies inside the image, so that a call
 * does not read or write the virtual pixels around it.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param x the left edge of the rectangle
 * @param y the top edge of the rectangle
 * @param columns the width of the rectangle
 * @param rows the height of the rectangle
 * @throw RangeError if the rectangle is not inside the image
 */
static void
check_pixel_geometry(const Image *image, long x, long y, long columns, long rows)
{
    if (x < 0 || y < 0 || columns < 0 || rows < 0
        || (unsigned long)x + columns > image->columns || (unsigned long)y + rows > image->rows)
    {
        rb_raise(rb_eRangeError, "geometry (%ldx%ld%+ld%+ld) exceeds image bounds",
                 columns, rows, x, y);
    }
}


struct PixelBufferToAry_Args {
    VALUE ary; //!< Qnil to make one of npixels
    const void *pixels;
    size_t npixels;
    StorageType type;
};


static VALUE
pixel_buffer_to_ary(VALUE arg)
{
    PixelBufferToAry_Args *args = (PixelBufferToAry_Args *)arg;
    size_t n;

    if (NIL_P(args->ary))
    {
        args->ary = rb_ary_new2((long)args->npixels);
    }

    if (args->type == QuantumPixel)
    {
        const Quantum *pixels = (const Quantum *)args->pixels;

        for (n = 0; n < args->npixels; n++)
        {
            rb_ary_push(args->ary, QUANTUM2NUM(pixels[n]));
        }
    }
    else
    {
        const double *pixels = (const double *)args->pixels;

        for (n = 0; n < args->npixels; n++)
        {
            rb_ary_push(args->ary, rb_float_new(pixels[n]));
        }
    }

    return args->ary;
}


/**
 * Extract pixel data from the image and returns it as an array of pixels. The "x", "y", "width" and
 * "height" parameters specify the rectangle to be extracted. The "map" parameter reflects the
 * expected ordering of the pixel array. It can be any combination or order of R = red, G = green,
 * B = blue, A = alpha, C = cyan, Y = yellow, M = magenta, K = black, or I = intensity (for
 * grayscale). If the "float" parameter is specified and true, the pixel data is returned as
 * floating-point numbers in the range [0..1]. By default the pixel data is returned as integers in
 * the range [0..QuantumRange].
 *
 * @overload dispatch(x, y, columns, rows, map, float = false)
 *   @param x [Numeric] The offset of the rectangle from the upper-left corner of the image.
 *   @param y [Numeric] The offset of the rectangle from the upper-left corner of the image.
 *   @param columns [Numeric] The width of the rectangle.
 *   @param rows [Numeric] The height of the rectangle.
 *   @param map [String]
 *   @param float [Boolean]
 *   @return [Array<Numeric>] an Array of pixel data
 */
VALUE
Image_dispatch(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    long x, y, columns, rows;
    unsigned long npixels;
    VALUE pixels_ary, map_arg;
    StorageType stg_type = QuantumPixel;
    char *map;
    size_t mapL;
    MagickBooleanType okay;
    ExceptionInfo *exception;
    VALUE buffer;
    void *pixels;
    PixelBufferStack stack;

    rm_check_readable(self);

    if (argc < 5 || argc > 6)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 5 or 6)", argc);
    }

    x       = NUM2LONG(argv[0]);
    y       = NUM2LONG(argv[1]);
    columns = NUM2LONG(argv[2]);
    rows    = NUM2LONG(argv[3]);
    map_arg = rb_str_new_frozen(StringValue(argv[4]));
    map     = StringValueCStr(map_arg);
    mapL    = strlen(map);
    if (argc == 6)
    {
        stg_type = RTEST(argv[5]) ? DoublePixel : QuantumPixel;
    }
    image = rm_check_readable(self);
    check_pixel_geometry(image, x, y, columns, rows);

    // Create the Ruby array for the pixels. Return this even if ExportImagePixels fails.
    pixels_ary = rb_ary_new();

    // Compute the size of the pixel array and allocate the memory.
    npixels = pixel_buffer_count(columns, rows, mapL);
    buffer = pixel_buffer_new(npixels, stg_type, &stack, &pixels);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ExportImagePixels, image, x, y, (size_t)columns, (size_t)rows, map, stg_type, pixels, exception);
    okay = call.read(self).cleanup(pixel_buffer_cleanup, (void *)buffer).release(exception).run<MagickBooleanType>();

    RB_GC_GUARD(map_arg);

    if (!okay)
    {
        DestroyExceptionInfo(exception);
        pixel_buffer_release(buffer);
        return pixels_ary;
    }

    if (rm_should_raise_exception(exception, RetainExceptionRetention))
    {
        pixel_buffer_release(buffer);
        rm_raise_exception(exception);
    }

    DestroyExceptionInfo(exception);

    // Free the buffer even if converting the pixels raises, such as NoMemoryError.
    PixelBufferToAry_Args args = { pixels_ary, (const void *)pixels, npixels, stg_type };
    rb_ensure(pixel_buffer_to_ary, (VALUE)&args, pixel_buffer_release, buffer);

    RB_GC_GUARD(buffer);
    RB_GC_GUARD(pixels_ary);

    return pixels_ary;
}


/**
 * Display the image to an X window screen.
 *
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [Magick::Image] self
 */
VALUE
Image_display(VALUE self)
{
    Image *image;
    Info *info;
    VALUE info_obj;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    if (image->rows == 0 || image->columns == 0)
    {
        rb_raise(rb_eArgError, "invalid image geometry (%" RMIuSIZE "x%" RMIuSIZE ")", image->rows, image->columns);
    }

    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    image = rm_check_readable(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DisplayImages(info, image, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DisplayImages(info, image);
    rm_check_image_exception(image, RetainOnError);
#endif

    RB_GC_GUARD(info_obj);

    return self;
}


/**
 * Return the dispose attribute as a DisposeType enum.
 *
 * @return [Magick::DisposeType] the dispose
 */
VALUE
Image_dispose(VALUE self)
{
    Image *image = rm_check_readable(self);
    return DisposeType_find(image->dispose);
}


/**
 * Set the dispose attribute.
 *
 * @param dispose [Magick::DisposeType] the dispose
 * @return [Magick::DisposeType] the given dispose
 */
VALUE
Image_dispose_eq(VALUE self, VALUE dispose)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(dispose, image->dispose, DisposeType);
    return dispose;
}


/**
 * Composites the overlay image into the target image.
 * The opacity of img is multiplied by dst_percentage and opacity of overlay is multiplied by
 * src_percentage.
 *
 * This method corresponds to the -dissolve option of ImageMagick's composite command.
 *
 * @overload dissolve(overlay, src_percent, dst_percent = -1.0, gravity = Magick::NorthWestGravity, x_offset = 0, y_offset = 0)
 *   @param overlay [Magick::Image, Magick::ImageList] The source image for the composite operation.
 *     Either an imagelist or an image. If an imagelist, uses the current image.
 *   @param src_percent [Numeric, String] Either a non-negative number or a string in the form "NN%".
 *     If src_percentage is a number it is interpreted as a percentage.
 *     Both 0.25 and "25%" mean 25%. This argument is required.
 *   @param dst_percent [Numeric, String] Either a non-negative number or a string in the form "NN%".
 *     If src_percentage is a number it is interpreted as a percentage.
 *     Both 0.25 and "25%" mean 25%. This argument may be omitted if no other arguments follow it.
 *     In this case the opacity of the target image is unchanged if src_percent is 100% or less.
 *     If it is more, the opacity of the target image is multiplied by 200%-src_percent.
 *   @param gravity [Magick::GravityType] the gravity for offset. the offsets are measured from the
 *     NorthWest corner by default.
 *   @param x_offset [Numeric] The x-offset. It is measured from the right side of the target image
 *     with NorthEastGravity, EastGravity or SouthEastGravity, from the position that centers the
 *     overlay with NorthGravity, SouthGravity or CenterGravity, and from the left side otherwise.
 *   @param y_offset [Numeric] The y-offset. It is measured from the bottom of the target image
 *     with SouthWestGravity, SouthGravity or SouthEastGravity, from the position that centers the
 *     overlay with WestGravity, EastGravity or CenterGravity, and from the top otherwise.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_dissolve(int argc, VALUE *argv, VALUE self)
{
    double src_percent, dst_percent = -1.0;
    long x_offset = 0L, y_offset = 0L;
    VALUE composite_image, ovly;

    rm_check_readable(self);

    if (argc < 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 6)", argc);
    }

    ovly = rm_cur_image(argv[0]);
    rm_check_writable(ovly);

    if (argc > 3)
    {
        get_composite_offsets(argc-3, &argv[3], self, ovly, &x_offset, &y_offset);
        // There must be 3 arguments left
        argc = 3;
    }

    switch (argc)
    {
        case 3:
            dst_percent = rm_percentage(argv[2], 1.0) * 100.0;
        case 2:
            src_percent = rm_percentage(argv[1], 1.0) * 100.0;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 6)", argc);
            break;
    }

    composite_image = special_composite(self, ovly, src_percent, dst_percent,
                                        x_offset, y_offset, DissolveCompositeOp);

    RB_GC_GUARD(composite_image);
    RB_GC_GUARD(ovly);

    return composite_image;
}


/**
 * Distort an image using the specified distortion type and its required arguments.
 * This method is equivalent to ImageMagick's -distort option.
 *
 * @overload distort(type, points, bestfit = false)
 *   @param type [Magick::DistortMethod] a DistortMethod value
 *   @param points [Array<Numeric>] an Array of Numeric values. The size of the array depends on the
 *     distortion type.
 *   @param bestfit [Boolean] If bestfit is enabled, and the distortion allows it, the destination
 *     image is adjusted to ensure the whole source image will just fit within the final destination
 *     image, which will be sized and offset accordingly.  Also in many cases the virtual offset of
 *     the source image will be taken into account in the mapping.
 *
 * @overload distort(type, points, bestfit = false)
 *   When a block is given, distort yields with a block argument you can optionally use to set attributes.
 *   They apply only to this call and are not kept on the image.
 *   - options.define("distort:viewport", "WxH+X+Y")
 *     - Specify the size and offset of the generated viewport image of the distorted image space. W and
 *       H are the width and height, and X and Y are the offset.
 *   - options.define("distort:scale", N)
 *     - N is an integer factor. Scale the output image (viewport or otherwise) by that factor without
 *       changing the viewed contents of the distorted image. This can be used either for
 *       'super-sampling' the image for a higher quality result, or for panning and zooming around
 *       the image (with appropriate viewport changes, or post-distort cropping and resizing).
 *   - options.verbose(true)
 *     - Attempt to output the internal coefficients, and the -fx equivalent to the distortion, for
         expert study, and debugging purposes. This may not be available for all distorts.
 *   @param type [Magick::DistortMethod] a DistortMethod value
 *   @param points [Array<Numeric>] an Array of Numeric values. The size of the array depends on the distortion type.
 *   @param bestfit [Boolean] If bestfit is enabled, and the distortion allows it, the destination
 *     image is adjusted to ensure the whole source image will just fit within the final destination
 *     image, which will be sized and offset accordingly.  Also in many cases the virtual offset of
 *     the source image will be taken into account in the mapping.
 *   @yield [opt_args]
 *   @yieldparam opt_args [Magick::OptionalMethodArguments]
 *
 * @return [Magick::Image] a new image
 * @example
 *   img.distort(Magick::ScaleRotateTranslateDistortion, [0]) do |options|
 *     options.define "distort:viewport", "44x44+15+0"
 *     options.define "distort:scale", 2
 *   end
 */
VALUE
Image_distort(int argc, VALUE *argv, VALUE self)
{
    Image *image, *clone = NULL, *new_image;
    VALUE pts, values_buf, artifacts;
    unsigned long n, npoints;
    DistortMethod distortion_method;
    double *values, *points;
    MagickBooleanType bestfit = MagickFalse;
    ExceptionInfo *exception;

    rm_check_readable(self);
    artifacts = rm_get_optional_arguments(self);

    switch (argc)
    {
        case 3:
            bestfit = (MagickBooleanType)RTEST(argv[2]);
        case 2:
            // Ensure pts is an array
            pts = rb_Array(argv[1]);
            VALUE_TO_ENUM(argv[0], distortion_method, DistortMethod);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (expected 2 or 3, got %d)", argc);
            break;
    }

    npoints = RARRAY_LEN(pts);
    values = ALLOCV_N(double, values_buf, npoints);

    for (n = 0; n < npoints; n++)
    {
        VALUE element = rb_ary_entry(pts, n);
        if (!rm_check_num2dbl(element))
        {
            rb_raise(rb_eTypeError, "type mismatch: %s given", rb_class2name(CLASS_OF(element)));
        }
        values[n] = NUM2DBL(element);
    }

    image = rm_check_readable(self);

    points = ALLOC_N(double, npoints);
    memcpy(points, values, npoints * sizeof(double));
    ALLOCV_END(values_buf);

    exception = AcquireExceptionInfo();
    if (!NIL_P(artifacts))
    {
        clone = shallow_clone(image, exception, xfree, points);
        set_optional_arguments(clone, artifacts, exception, xfree, points);
    }
    DECLARE_GVL_CALL(call, DistortImage, clone ? clone : image, distortion_method, npoints, points, bestfit, exception);
    new_image = call.read(self).destroy(clone).free_buffer(points).release(exception).run<Image *>();
    if (clone)
    {
        DestroyImage(clone);
    }
    xfree(points);
    // Do this before a warning is written, since another thread can destroy the image then.
    restore_optional_arguments(new_image, image, artifacts, exception);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(pts);
    RB_GC_GUARD(artifacts);

    return rm_image_new(new_image);
}


/**
 * Compares one or more image channels of an image to a reconstructed image and returns the
 * specified distortion metric.
 *
 * @overload distortion_channel(reconstructed_image, metric, channel = Magick::AllChannels)
 *   @param reconstructed_image [Magick::Image, Magick::ImageList] Either an imagelist or an
 *     image. If an imagelist, uses the current image.
 *   @param metric [Magick::MetricType] The desired distortion metric.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload distortion_channel(reconstructed_image, metric, *channels)
 *   @param reconstructed_image [Magick::Image, Magick::ImageList] Either an imagelist or an
 *     image. If an imagelist, uses the current image.
 *   @param metric [Magick::MetricType] The desired distortion metric.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Float] the image channel distortion
 */
VALUE
Image_distortion_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *reconstruct;
    ChannelType channels;
    ExceptionInfo *exception;
    MetricType metric;
    VALUE rec;
    double distortion;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_6)
    Image *clone;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 2)
    {
        raise_ChannelType_error(argv[argc-1]);
    }
    if (argc < 2)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or more)", argc);
    }

    rec = rm_cur_image(argv[0]);
    reconstruct = rm_check_readable(rec);
    image = rm_check_readable(self);
    VALUE_TO_ENUM(argv[1], metric, MetricType);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, image_distortion, masked, reconstruct, metric, &distortion, exception);
    okay = call.read(self).destroy(masked).read(rec).release(exception).run<MagickBooleanType>();
    END_CHANNEL_CLONE(masked);
#else
    clone = shallow_clone(image, exception);
    DECLARE_GVL_CALL(call, GetImageChannelDistortion, clone, reconstruct, channels, metric, &distortion, exception);
    okay = call.read(self).destroy(clone).read(rec).release(exception).run<MagickBooleanType>();
    DestroyImage(clone);
#endif

    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    if (!okay)
    {
        rm_ensure_result(NULL);
    }

    RB_GC_GUARD(rec);

    return rb_float_new(distortion);
}


/**
 * Implement marshalling.
 *
 * @param depth [Object] unused
 * @return [String] a string representing the dumped image
 */
VALUE
Image__dump(VALUE self, VALUE depth)
{
    Image *image;
    ImageInfo *info;
    void *blob;
    size_t length;
    DumpedImage mi;
    VALUE str;
    ExceptionInfo *exception;

    if (OBJ_FROZEN(self))
    {
        return write_copy(self, Image__dump, depth);
    }

    image = rm_check_readable(self);

    info = CloneImageInfo(NULL);
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    strlcpy(info->magick, image->magick, sizeof(info->magick));

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ImageToBlob, info, image, &length, exception);
    blob = call.update(self).release(info).release(exception).free_result().run<void *>();

    // Free ImageInfo first - error handling may raise an exception
    DestroyImageInfo(info);

    if (blob && exception->severity >= ErrorException)
    {
        magick_free((void*)blob);
        blob = NULL;
        length = 0;
    }
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    if (!blob)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

    // Create a header for the blob: ID and version
    // numbers, followed by the length of the magick
    // string stored as a byte, followed by the
    // magick string itself.
    mi.id = DUMPED_IMAGE_ID;
    mi.mj = DUMPED_IMAGE_MAJOR_VERS;
    mi.mi = DUMPED_IMAGE_MINOR_VERS;
    strlcpy(mi.magick, image->magick, sizeof(mi.magick));
    mi.len = (unsigned char) min((size_t)UCHAR_MAX, rm_strnlen_s(mi.magick, sizeof(mi.magick)));

    // Concatenate the blob onto the header & return the result
    str = rb_str_new((char *)&mi, (long)(mi.len+offsetof(DumpedImage, magick)));
    str = rb_str_buf_cat(str, (char *)blob, (long)length);
    magick_free((void*)blob);

    RB_GC_GUARD(str);

    return str;
}




/**
 * Calls block once for each profile in the image, passing the profile name and value as parameters.
 *
 * @yield [name, val]
 * @yieldparam name [String] the profile name
 * @yieldparam val [String] the profile value
 * @return [Object] the last value returned by the block
 */
VALUE
Image_each_profile(VALUE self)
{
    Image *image;
    VALUE names, name = Qnil;
    VALUE val = Qnil;
    char *profile_name;
    const StringInfo *profile;
    long i;

    if (OBJ_FROZEN(self))
    {
        return read_copy(self, Image_each_profile);
    }

    image = rm_check_readable(self);
    ResetImageProfileIterator(image);

    names = rb_ary_new();

    profile_name = GetNextImageProfile(image);
    while (profile_name)
    {
        rb_ary_push(names, rb_str_new2(profile_name));
        profile_name = GetNextImageProfile(image);
    }

    for (i = 0; i < RARRAY_LEN(names); i++)
    {
        name = rb_ary_entry(names, i);
        image = rm_check_readable(self);
        profile = GetImageProfile(image, StringValueCStr(name));
        val = rb_yield(rb_assoc_new(name, profile ? rb_str_new((char *)profile->datum, (long)profile->length) : Qnil));
    }

    RB_GC_GUARD(names);
    RB_GC_GUARD(name);
    RB_GC_GUARD(val);

    return val;
}


/**
 * Find edges in an image. "radius" defines the radius of the convolution filter.
 *
 * @overload edge(radius = 0.0)
 *   @param radius [Numeric] The radius of the convolution filter.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_edge(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double radius = 0.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, EdgeImage, image, radius, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


// aliases for common use of structure types; BlurImage, CharcoalImage, EmbossImage, GaussianBlurImage, SharpenImage
typedef GVL_STRUCT_TYPE(BlurImage) GVL_STRUCT_TYPE(effect_image);

/**
 * Call one of the effects methods.
 *
 * No Ruby usage (internal function)
 *
 * @param self this object
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param effector the effector to call
 * @return a new image
 */
static VALUE
effect_image(VALUE self, int argc, VALUE *argv, gvl_function_t fp)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    double radius = 0.0, sigma = 1.0;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 2:
            sigma = NUM2DBL(argv[1]);
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
            break;
    }

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL_FP(call, effect_image, fp, image, radius, sigma, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Adds a 3-dimensional effect.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow and memory hungry. For example, a sigma of 30 can take many
 * seconds on a 640x480 image. A very large sigma can make it try to allocate tens of gigabytes.
 * A radius of 1.0 or more sets the kernel size instead. A radius much smaller than sigma is
 * faster, but it cuts off the kernel and changes the result.
 *
 * @overload emboss(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_emboss(int argc, VALUE *argv, VALUE self)
{
    return effect_image(self, argc, argv, GVL_FUNC(EmbossImage));
}


/**
 * Encipher an image.
 *
 * @param passphrase [String] the passphrase with which to encipher
 * @return [Magick::Image] a new image
 * @example
 *   enciphered_img = img.encipher("magic word")
 */
VALUE
Image_encipher(VALUE self, VALUE passphrase)
{
    Image *image, *new_image;
    char *pf;
    ExceptionInfo *exception;
    MagickBooleanType okay;

    image = rm_check_readable(self);
    passphrase = rb_str_new_frozen(StringValue(passphrase));
    pf = StringValueCStr(passphrase);      // ensure passphrase is a string
    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, EncipherImage, new_image, pf, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    rm_check_exception(exception, new_image, DestroyOnError);
    if (!okay)
    {
        DestroyImage(new_image);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eRuntimeError, "EncipherImage failed for unknown reason.");
    }

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(passphrase);

    return rm_image_new(new_image);
}



/**
 * Return endian option for images that support it.
 *
 * @return [Magick::EndianType] the endian option
 */
VALUE
Image_endian(VALUE self)
{
    Image *image = rm_check_readable(self);
    return EndianType_find(image->endian);
}


/**
 * Set endian option for images that support it.
 *
 * @param type [Magick::EndianType] the endian type
 * @return [Magick::EndianType] the given type
 */
VALUE
Image_endian_eq(VALUE self, VALUE type)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(type, image->endian, EndianType);
    return type;
}

/**
 * Apply a digital filter that improves the quality of a noisy image.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_enhance(VALUE self)
{
    Image *image, *new_image;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, EnhanceImage, image, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Apply a histogram equalization to the image.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_equalize(VALUE self)
{
    Image *image, *new_image;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, EqualizeImage, new_image, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, EqualizeImage, new_image);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Applies a histogram equalization to the image. Only the specified channels are equalized.
 *
 * @overload equalize_channel(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload equalize_channel(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_equalize_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
    ChannelType channels;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, EqualizeImage, new_image, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, EqualizeImageChannel, new_image, channels);
    call.read(self).destroy(new_image).run<void>();

    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Reset the image to the background color.
 *
 * @return [Magick::Image] self
 */
VALUE
Image_erase_bang(VALUE self)
{
    Image *image;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SetImageBackgroundColor, image, exception);
    call.update(self).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SetImageBackgroundColor, image);
    call.update(self).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    return self;
}


/**
 * Lightweight crop.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - christy says "does not respect the virtual page offset (-page) and does
 *     not update the page offset and its more efficient than cropping."
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @param x the x position for the start of the rectangle
 * @param y the y position for the start of the rectangle
 * @param width the width of the rectangle, > 0
 * @param height the height of the rectangle, > 0
 * @return self if bang, otherwise a new image
 * @see Image_excerpt
 * @see Image_excerpt_bang
 * @see Image_crop
 * @see Image_crop_bang
 */
static VALUE
excerpt(int bang, VALUE self, VALUE x, VALUE y, VALUE width, VALUE height)
{
    Image *image, *new_image;
    RectangleInfo rect;
    long columns, rows;
    ExceptionInfo *exception;

    memset(&rect, '\0', sizeof(rect));
    rect.x = NUM2LONG(x);
    rect.y = NUM2LONG(y);
    columns = NUM2LONG(width);
    rows = NUM2LONG(height);

    image = bang ? rm_check_frozen(self) : rm_check_readable(self);

    // For a height of 0, ImageMagick clones the image in its full size, and reads outside of the
    // pixels when it fills the clone. It refuses a width of 0 and a negative size by itself.
    if (columns <= 0 || rows <= 0)
    {
        rb_raise(rb_eArgError, "width and height must be > 0 (%ldx%ld given)", columns, rows);
    }
    rect.width = (size_t)columns;
    rect.height = (size_t)rows;

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ExcerptImage, image, &rect, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}


/**
 * This method is very similar to crop.
 * It extracts the rectangle specified by its arguments from the image and returns it as a new
 * image. However, excerpt does not respect the virtual page offset and does not update the page
 * offset and is more efficient than cropping.
 *
 * @param x [Numeric] the x position for the start of the rectangle
 * @param y [Numeric] the y position for the start of the rectangle
 * @param width [Numeric] the width of the rectangle, > 0
 * @param height [Numeric] the height of the rectangle, > 0
 * @return [Magick::Image] a new image
 * @raise [ArgumentError] if the width or height is not positive
 * @see Image#excerpt!
 * @see Image#crop
 * @see Image#crop!
 */
VALUE
Image_excerpt(VALUE self, VALUE x, VALUE y, VALUE width, VALUE height)
{
    rm_check_readable(self);
    return excerpt(False, self, x, y, width, height);
}


/**
 * In-place form of {Magick::Image#excerpt}.
 *
 * This method is very similar to crop.
 * It extracts the rectangle specified by its arguments from the image and returns it as a new
 * image.  However, excerpt does not respect the virtual page offset and does not update the page
 * offset and is more efficient than cropping.
 *
 * @param x [Numeric] the x position for the start of the rectangle
 * @param y [Numeric] the y position for the start of the rectangle
 * @param width [Numeric] the width of the rectangle, > 0
 * @param height [Numeric] the height of the rectangle, > 0
 * @return [Magick::Image] self
 * @raise [ArgumentError] if the width or height is not positive
 * @see Image#excerpt
 * @see Image#crop
 * @see Image#crop!
 */
VALUE
Image_excerpt_bang(VALUE self, VALUE x, VALUE y, VALUE width, VALUE height)
{
    rm_check_frozen(self);
    return excerpt(True, self, x, y, width, height);
}


/**
 * Extracts the pixel data from the specified rectangle and returns it as an array of Integer
 * values. The array returned by {Magick::Image#export_pixels} is suitable for use as an argument
 * to {Magick::Image#import_pixels}.
 *
 * @overload export_pixels(x = 0, y = 0, cols = self.columns, rows = self.rows, map = "RGB")
 *   @param x [Numeric] The offset of the rectangle from the upper-left corner of the image.
 *   @param y [Numeric] The offset of the rectangle from the upper-left corner of the image.
 *   @param cols [Numeric] The width of the rectangle.
 *   @param rows [Numeric] The height of the rectangle.

 *   @param map [String] A string that describes which pixel channel data is desired and the order
 *     in which it should be stored. It can be any combination or order of R = red, G = green, B =
 *     blue, A = alpha, C = cyan, Y = yellow, M = magenta, K = black, I = intensity (for grayscale),
 *     or P = pad.
 *   @return [Array<Numeric>] array of pixels
 */
VALUE
Image_export_pixels(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    long x_off = 0L, y_off = 0L, cols = 0L, rows = 0L;
    long npixels;
    MagickBooleanType okay;
    const char *map = "RGB";
    void *pixels;
    PixelBufferStack stack;
    VALUE ary, buffer, map_arg = Qnil;
    ExceptionInfo *exception;


    rm_check_readable(self);

    switch (argc)
    {
        case 5:
            map_arg = rb_str_new_frozen(StringValue(argv[4]));
            map   = StringValueCStr(map_arg);
        case 4:
            rows  = NUM2LONG(argv[3]);
        case 3:
            cols  = NUM2LONG(argv[2]);
        case 2:
            y_off = NUM2LONG(argv[1]);
        case 1:
            x_off = NUM2LONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 5)", argc);
            break;
    }

    image = rm_check_readable(self);
    if (argc < 3)
    {
        cols = (long)image->columns;
    }
    if (argc < 4)
    {
        rows = (long)image->rows;
    }
    if (cols == 0 || rows == 0)
    {
        rb_raise(rb_eArgError, "invalid extract geometry");
    }
    check_pixel_geometry(image, x_off, y_off, cols, rows);


    npixels = (long)pixel_buffer_count(cols, rows, strlen(map));
    buffer = pixel_buffer_new((size_t)npixels, QuantumPixel, &stack, &pixels);

    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, ExportImagePixels, image, x_off, y_off, (size_t)cols, (size_t)rows, map, QuantumPixel, pixels, exception);
    okay = call.read(self).cleanup(pixel_buffer_cleanup, (void *)buffer).release(exception).run<MagickBooleanType>();
    if (!okay)
    {
        pixel_buffer_release(buffer);
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);

        // ExportImagePixels can fail without an error, or with only a warning.
        rm_magick_error("ExportImagePixels failed with no explanation.");
    }

    DestroyExceptionInfo(exception);

    // Free the buffer even if converting the pixels raises, such as NoMemoryError.
    PixelBufferToAry_Args args = { Qnil, (const void *)pixels, (size_t)npixels, QuantumPixel };
    ary = rb_ensure(pixel_buffer_to_ary, (VALUE)&args, pixel_buffer_release, buffer);

    RB_GC_GUARD(ary);
    RB_GC_GUARD(buffer);
    RB_GC_GUARD(map_arg);

    return ary;
}


/**
 * If width or height is greater than the target image's width or height, extends the width and
 * height of the target image to the specified values.  The new pixels are set to the background
 * color. If width or height is less than the target image's width or height, crops the target
 * image.
 *
 * @overload extent(width, height, x = 0, y = 0)
 *   @param width [Numeric] The width of the new image
 *   @param height [Numeric] The height of the new image
 *   @param x [Numeric] The upper-left corner of the image is placed at -x in the new image.
 *   @param y [Numeric] The upper-left corner of the image is placed at -y in the new image.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_extent(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    RectangleInfo geometry;
    long height, width;
    ExceptionInfo *exception;

    rm_check_readable(self);

    if (argc < 2 || argc > 4)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (expected 2 to 4, got %d)", argc);
    }

    geometry.y = geometry.x = 0L;
    switch (argc)
    {
        case 4:
            geometry.y = NUM2LONG(argv[3]);
        case 3:
            geometry.x = NUM2LONG(argv[2]);
        default:
            geometry.height = height = NUM2LONG(argv[1]);
            geometry.width = width = NUM2LONG(argv[0]);
            break;
    }

    // Use the signed versions of these two values to test for < 0
    if (height <= 0L || width <= 0L)
    {
        if (geometry.x == 0 && geometry.y == 0)
        {
            rb_raise(rb_eArgError, "invalid extent geometry %ldx%ld", width, height);
        }
        else
        {
            rb_raise(rb_eArgError, "invalid extent geometry %ldx%ld+%" RMIdSIZE "+%" RMIdSIZE "",
                     width, height, geometry.x, geometry.y);
        }
    }


    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, ExtentImage, image, &geometry, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Extracts the pixel data from the specified rectangle and returns it as a string.
 *
 * @overload export_pixels_to_str(x = 0, y = 0, cols = self.columns, rows = self.rows, map = "RGB", type = Magick::CharPixel)
 *   @param x [Numeric] The offset of the rectangle from the upper-left corner of the image.
 *   @param y [Numeric] The offset of the rectangle from the upper-left corner of the image.
 *   @param cols [Numeric] The width of the rectangle.
 *   @param rows [Numeric] The height of the rectangle.
 *   @param map [String] A string that describes which pixel channel data is desired and the order
 *     in which it should be stored. It can be any combination or order of R = red, G = green, B =
 *     blue, A = alpha, C = cyan, Y = yellow, M = magenta, K = black, I = intensity (for grayscale),
 *     or P = pad.
 *   @param type [Magick::StorageType] A StorageType value that specifies the C datatype to which
 *     the pixel data will be converted.
 *   @return [String] the pixel data
 */
VALUE
Image_export_pixels_to_str(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    long x_off = 0L, y_off = 0L, cols = 0L, rows = 0L;
    unsigned long npixels;
    size_t sz;
    MagickBooleanType okay;
    const char *map = "RGB";
    StorageType type = CharPixel;
    VALUE string, map_arg = Qnil;
    ExceptionInfo *exception;

    rm_check_readable(self);

    switch (argc)
    {
        case 6:
            VALUE_TO_ENUM(argv[5], type, StorageType);
        case 5:
            map_arg = rb_str_new_frozen(StringValue(argv[4]));
            map   = StringValueCStr(map_arg);
        case 4:
            rows  = NUM2LONG(argv[3]);
        case 3:
            cols  = NUM2LONG(argv[2]);
        case 2:
            y_off = NUM2LONG(argv[1]);
        case 1:
            x_off = NUM2LONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 6)", argc);
            break;
    }

    image = rm_check_readable(self);
    if (argc < 3)
    {
        cols = (long)image->columns;
    }
    if (argc < 4)
    {
        rows = (long)image->rows;
    }
    if (cols == 0 || rows == 0)
    {
        rb_raise(rb_eArgError, "invalid extract geometry");
    }
    check_pixel_geometry(image, x_off, y_off, cols, rows);


    npixels = pixel_buffer_count(cols, rows, strlen(map));
    switch (type)
    {
        case CharPixel:
            sz = sizeof(unsigned char);
            break;
        case ShortPixel:
            sz = sizeof(unsigned short);
            break;
        case DoublePixel:
            sz = sizeof(double);
            break;
        case FloatPixel:
            sz = sizeof(float);
            break;
        case LongPixel:
            sz = sizeof(unsigned int);
            break;
        case QuantumPixel:
            sz = sizeof(Quantum);
            break;
        case UndefinedPixel:
        default:
            rb_raise(rb_eArgError, "undefined storage type");
            break;
    }

    // Allocate a string long enough to hold the exported pixel data.
    // Get a pointer to the buffer.
    if (npixels != 0 && sz > (size_t)LONG_MAX / npixels)
    {
        rb_raise(rb_eRangeError, "pixel buffer dimensions too large");
    }
    string = rb_str_new2("");
    rb_str_resize(string, (long)(sz * npixels));

    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, ExportImagePixels, image, x_off, y_off, (size_t)cols, (size_t)rows, map, type, (void *)RSTRING_PTR(string), exception);
    okay = call.read(self).release(exception).run<MagickBooleanType>();
    if (!okay)
    {
        // Let GC have the string buffer.
        rb_str_resize(string, 0);
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);

        // ExportImagePixels can fail without an error, or with only a warning.
        rm_magick_error("ExportImagePixels failed with no explanation.");
    }

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(string);
    RB_GC_GUARD(map_arg);

    return string;
}


/**
 * The extract_info attribute reader.
 *
 * @return [Magick::Rectangle] the Rectangle object
 */
VALUE
Image_extract_info(VALUE self)
{
    Image *image = rm_check_readable(self);
    return Import_RectangleInfo(&image->extract_info);
}


/**
 * Set the extract_info attribute.
 *
 * @param rect [Magick::Rectangle] the Rectangle object
 * @return [Magick::Rectangle] the given value
 */
VALUE
Image_extract_info_eq(VALUE self, VALUE rect)
{
    Image *image = rm_check_frozen(self);
    RectangleInfo extract_info = image->extract_info;

    Export_RectangleInfo(&extract_info, rect);
    image = rm_check_frozen(self);
    image->extract_info = extract_info;
    return rect;
}


/**
 * Get image filename.
 *
 * @return [String] the filename
 */
VALUE
Image_filename(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(filename, str);
}


/**
 * Return the image file size.
 *
 * @return [Integer] the file size
 */
VALUE Image_filesize(VALUE self)
{
    Image *image = rm_check_readable(self);
    return INT2FIX(GetBlobSize(image));
}


/**
 * Get filter type.
 *
 * @return [Magick::FilterType] the filter
 */
VALUE
Image_filter(VALUE self)
{
    Image *image = rm_check_readable(self);
    return FilterType_find(image->filter);
}


/**
 * Set filter type.
 *
 * @param filter [Magick::FilterType] the filter
 * @return [Magick::FilterType] the given filter
 */
VALUE
Image_filter_eq(VALUE self, VALUE filter)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(filter, image->filter, FilterType);
    return filter;
}


/**
 * This interesting method searches for a rectangle in the image that is similar to the target.
 * For the rectangle to be similar each pixel in the rectangle must match the corresponding pixel in
 * the target image within the range specified by the fuzz attribute of the image. The fuzz
 * attribute of the target is not used.
 *
 * @overload find_similar_region(target, x = 0, y = 0)
 *   @param target [Magick::Image, Magick::ImageList] An image that forms the target of the
 *     search. This image can be any size. Either an imagelist or an image. If an imagelist, uses
 *     the current image.
 *   @param x [Numeric] The starting x-offsets for the search.
 *   @param y [Numeric] The starting y-offsets for the search.
 *   @return [Array<Numeric>, nil] If the search succeeds, the return value is an array with 2 elements.
 *     These elements are the x- and y-offsets of the matching rectangle.
 *     If the search fails the return value is nil.
 */
VALUE
Image_find_similar_region(int argc, VALUE *argv, VALUE self)
{
    Image *image, *target;
    VALUE region, targ;
    ssize_t x = 0L, y = 0L;
    ExceptionInfo *exception;
    MagickBooleanType okay;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 3:
            y = NUM2LONG(argv[2]);
        case 2:
            x = NUM2LONG(argv[1]);
        case 1:
            targ = rm_cur_image(argv[0]);
            target = rm_check_readable(targ);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 3)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, IsEquivalentImage, image, target, &x, &y, exception);
    okay = call.read(self).read(targ).release(exception).run<MagickBooleanType>();
#else
    DECLARE_GVL_CALL(call, IsImageSimilar, image, target, &x, &y, exception);
    okay = call.read(self).read(targ).release(exception).run<MagickBooleanType>();
#endif
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);

    if (!okay)
    {
        return Qnil;
    }

    region = rb_ary_new2(2);
    rb_ary_store(region, 0L, LONG2NUM(x));
    rb_ary_store(region, 1L, LONG2NUM(y));

    RB_GC_GUARD(region);
    RB_GC_GUARD(targ);

    return region;
}


// aliases for common use of structure types; FlopImage, FlipImage
typedef GVL_STRUCT_TYPE(FlipImage) GVL_STRUCT_TYPE(flipflop);

/**
 * Call a flipflopper (a function that either flips or flops the image).
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @param flipflopper the flip/flop method to call
 * @return self if bang, otherwise a new image
 * @see Image_flip
 * @see Image_flip_bang
 * @see Image_flop
 * @see Image_flop_bang
 */
static VALUE
flipflop(int bang, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    ExceptionInfo *exception;

    image = rm_image_get(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL_FP(call, flipflop, fp, image, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}


/**
 * Create a vertical mirror image by reflecting the pixels around the central x-axis.
 *
 * @return [Magick::Image] a new image
 * @see Image#flip!
 * @see Image#flop
 * @see Image#flop!
 */
VALUE
Image_flip(VALUE self)
{
    rm_check_readable(self);
    return flipflop(False, self, GVL_FUNC(FlipImage));
}


/**
 * Create a vertical mirror image by reflecting the pixels around the central x-axis.
 * In-place form of {Image#flip}.
 *
 * @return [Magick::Image] self
 * @see Image#flip
 * @see Image#flop
 * @see Image#flop!
 */
VALUE
Image_flip_bang(VALUE self)
{
    rm_check_frozen(self);
    return flipflop(True, self, GVL_FUNC(FlipImage));
}


/**
 * Create a horizontal mirror image by reflecting the pixels around the central y-axis.
 *
 * @return [Magick::Image] a new image
 * @see Image#flop!
 * @see Image#flip
 * @see Image#flip!
 */
VALUE
Image_flop(VALUE self)
{
    rm_check_readable(self);
    return flipflop(False, self, GVL_FUNC(FlopImage));
}


/**
 * Create a horizontal mirror image by reflecting the pixels around the central y-axis.
 * In-place form of {Image#flop}.
 *
 * @return [Magick::Image] self
 * @see Image#flop
 * @see Image#flip
 * @see Image#flip!
 */
VALUE
Image_flop_bang(VALUE self)
{
    rm_check_frozen(self);
    return flipflop(True, self, GVL_FUNC(FlopImage));
}


/**
 * Return the image encoding format. For example, "GIF" or "PNG".
 *
 * @return [String, nil] the encoding format
 */
VALUE
Image_format(VALUE self)
{
    Image *image;
    const MagickInfo *magick_info;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    if (*image->magick)
    {
        // Deliberately ignore the exception info!
        exception = AcquireExceptionInfo();
        magick_info = GetMagickInfo(image->magick, exception);
        DestroyExceptionInfo(exception);
        return magick_info ? rb_str_new2(magick_info->name) : Qnil;
    }

    return Qnil;
}


/**
 * Set the image encoding format. For example, "GIF" or "PNG".
 *
 * @param magick [String] the encoding format
 * @return [String] the given value
 */
VALUE
Image_format_eq(VALUE self, VALUE magick)
{
    Image *image;
    const MagickInfo *m;
    char *mgk;
    ExceptionInfo *exception;

    rm_check_frozen(self);

    mgk = StringValueCStr(magick);

    exception = AcquireExceptionInfo();
    m = GetMagickInfo(mgk, exception);
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    if (!m)
    {
        rb_raise(rb_eArgError, "unknown format: %s", mgk);
    }


    image = rm_check_frozen(self);
    strlcpy(image->magick, m->name, sizeof(image->magick));
    return magick;
}


/**
 * Check that the offset of the image and the bevels fit in a side of the frame,
 * as FrameImage assumes, and that the frame size fits in ssize_t, whose maximum
 * is SIZE_MAX / 2.
 *
 * No Ruby usage (internal function)
 *
 * @param image_size the width or the height of the image
 * @param size the width of the left and right sides, or the height of the top and
 *   bottom sides
 * @param offset the x or the y offset of the image
 * @param inner_bevel the width of the inner bevel
 * @param outer_bevel the width of the outer bevel
 * @return true if they fit
 */
static bool
frame_side_fits(size_t image_size, long size, ssize_t offset, ssize_t inner_bevel, ssize_t outer_bevel)
{
    unsigned long long bevels;

    if (size < 0 || offset < 0 || inner_bevel < 0 || outer_bevel < 0 ||
        (unsigned long long) size > (SIZE_MAX / 2 - image_size) / 2)
    {
        return false;
    }
    bevels = (unsigned long long) inner_bevel + (unsigned long long) outer_bevel;
    return (unsigned long long) offset >= bevels &&
           (unsigned long long) offset + bevels <= 2 * (unsigned long long) size;
}


/**
 * Add a simulated three-dimensional border around the image.
 *
 * @overload frame(width = 25, height = 25, x = 25, y = 25, inner_bevel = 6, outer_bevel = 6, color = self.matte_color)
 *   @param width [Numeric] The width of the left and right sides.
 *   @param height [Numeric] The height of the top and bottom sides.
 *   @param x [Numeric] The offset of the image from the upper-left outside corner of the border. It
 *     must be at least inner_bevel + outer_bevel, and at most twice the width less that sum.
 *   @param y [Numeric] The offset of the image from the upper-left outside corner of the border. It
 *     must be at least inner_bevel + outer_bevel, and at most twice the height less that sum.
 *   @param inner_bevel [Numeric] The width of the inner shadows of the border.
 *   @param outer_bevel [Numeric] The width of the outer shadows of the border.
 *   @param color [Magick::Pixel, String] The border color.
 *   @return [Magick::Image] a new image.
 *   @raise [ArgumentError] if the offset of the image and the bevels do not fit in the frame, or
 *     the frame is too large.
 */
VALUE
Image_frame(int argc, VALUE *argv, VALUE self)
{
    Image *image, *clone = NULL, *new_image;
    ExceptionInfo *exception;
    FrameInfo frame_info;
    PixelColor matte_color;
    long width = 25, height = 25;

    image = rm_check_readable(self);
    matte_color = image->matte_color;

    frame_info.x = 25;
    frame_info.y = 25;
    frame_info.inner_bevel = 6;
    frame_info.outer_bevel = 6;

    switch (argc)
    {
        case 7:
            Color_to_PixelColor(&matte_color, argv[6]);
        case 6:
            frame_info.outer_bevel = NUM2LONG(argv[5]);
        case 5:
            frame_info.inner_bevel = NUM2LONG(argv[4]);
        case 4:
            frame_info.y = NUM2LONG(argv[3]);
        case 3:
            frame_info.x = NUM2LONG(argv[2]);
        case 2:
            height = NUM2LONG(argv[1]);
        case 1:
            width = NUM2LONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 7)", argc);
            break;
    }

    image = rm_check_readable(self);
    if (!frame_side_fits(image->columns, width, frame_info.x, frame_info.inner_bevel, frame_info.outer_bevel) ||
        !frame_side_fits(image->rows, height, frame_info.y, frame_info.inner_bevel, frame_info.outer_bevel))
    {
        rb_raise(rb_eArgError, "invalid frame geometry: width=%ld, height=%ld, x=%ld, y=%ld, inner_bevel=%ld, outer_bevel=%ld",
                 width, height, (long) frame_info.x, (long) frame_info.y,
                 (long) frame_info.inner_bevel, (long) frame_info.outer_bevel);
    }
    frame_info.width = image->columns + 2 * (size_t) width;
    frame_info.height = image->rows + 2 * (size_t) height;

    exception = AcquireExceptionInfo();
    if (argc == 7)
    {
        clone = shallow_clone(image, exception);
        clone->matte_color = matte_color;
        image = clone;
    }
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, FrameImage, image, &frame_info, image->compose, exception);
#else
    DECLARE_GVL_CALL(call, FrameImage, image, &frame_info, exception);
#endif
    new_image = call.read(self).destroy(clone).release(exception).run<Image *>();
    if (clone)
    {
        DestroyImage(clone);
    }
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Convert direct to memory image formats from string data.
 *
 * @overload from_blob(blob)
 *   @param blob [String] the blob data
 *
 * @overload from_blob(blob)
 *   This yields {Magick::Image::Info} to the block as its argument.
 *   @param blob [String] the blob data
 *   @yield [info]
 *   @yieldparam info [Magick::Image::Info]
 *
 * @return [Array<Magick::Image>] an array of new images
 * @see Image#to_blob
 */
VALUE
Image_from_blob(VALUE klass ATTRIBUTE_UNUSED, VALUE blob_arg)
{
    Image *images;
    Info *info;
    VALUE info_obj;
    ExceptionInfo *exception;
    void *blob;
    size_t length;

    rm_str2cstr(&blob_arg, &length);
    blob_arg = rb_str_new_frozen(blob_arg);
    blob = (void *) RSTRING_PTR(blob_arg);

    // Get a new Info object - run the parm block if supplied
    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, BlobToImage, info,  blob, (size_t)length, exception);
    images = call.read(info_obj).release(exception).run<Image *>();
    rm_check_exception(exception, images, DestroyOnError);

    DestroyExceptionInfo(exception);

    rm_ensure_result(images);
    rm_set_option_artifacts(images, info);

    RB_GC_GUARD(info_obj);
    RB_GC_GUARD(blob_arg);

    return array_from_synced_images(images, info);
}


/**
 * Set the function on a channel.
 *
 * @overload function_channel(function, *args, channel = Magick::AllChannels)
 *   @param function [Magick::MagickFunction] the function
 *   @param *args [Numeric] One or more floating-point numbers.
 *     The number of parameters depends on the function. See the ImageMagick documentation for
 *     details.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload function_channel(function, *args, *channels)
 *   @param function [Magick::MagickFunction] the function
 *   @param *args [Numeric] One or more floating-point numbers.
 *     The number of parameters depends on the function. See the ImageMagick documentation for
 *     details.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 * @see https://www.imagemagick.org/script/command-line-options.php#function
 */
VALUE
Image_function_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickFunction function;
    unsigned long n, nparms;
    VALUE values_buf;
    double *values, *parms;
    ChannelType channels;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // The number of parameters depends on the function.
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "no function specified");
    }

    VALUE_TO_ENUM(argv[0], function, MagickFunction);
    argc -= 1;
    argv += 1;

    switch (function)
    {
        case PolynomialFunction:
            if (argc == 0)
            {
                rb_raise(rb_eArgError, "PolynomialFunction requires at least one argument.");
            }
            break;
        case SinusoidFunction:
        case ArcsinFunction:
        case ArctanFunction:
           if (argc < 1 || argc > 4)
           {
               rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 4)", argc);
           }
           break;
        default:
            rb_raise(rb_eArgError, "undefined function");
            break;
    }

    nparms = argc;
    values = ALLOCV_N(double, values_buf, nparms);

    for (n = 0; n < nparms; n++)
    {
        VALUE element = argv[n];
        if (!rm_check_num2dbl(element))
        {
            rb_raise(rb_eTypeError, "type mismatch: %s given", rb_class2name(CLASS_OF(element)));
        }
        values[n] = NUM2DBL(element);
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

    parms = ALLOC_N(double, nparms);
    memcpy(parms, values, nparms * sizeof(double));
    ALLOCV_END(values_buf);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, FunctionImage, new_image, function, nparms, parms, exception);
    call.read(self).destroy(new_image).free_buffer(parms).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
#else
    DECLARE_GVL_CALL(call, FunctionImageChannel, new_image, channels, function, nparms, parms, exception);
    call.read(self).destroy(new_image).free_buffer(parms).release(exception).run<void>();
#endif
    xfree(parms);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Get the distance within which colors are considered equal.
 * By default the color must be exact.
 * Use this attribute to match colors that are close to the target color in RGB space.
 *
 * @return [Float] the fuzz
 * @see Info#fuzz
 */
VALUE
Image_fuzz(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(fuzz, dbl);
}


/**
 * Set the distance within which colors are considered equal.
 *
 * @param fuzz [String, Numeric] The argument may be a floating-point numeric value or a string in the
 *   form "NN%".
 * @return [String, Numeric] the given value
 * @see Info#fuzz=
 */
VALUE
Image_fuzz_eq(VALUE self, VALUE fuzz)
{
    rm_check_frozen(self);
    double value = rm_fuzz_to_dbl(fuzz);
    Image *image = rm_check_frozen(self);
    image->fuzz = value;
    return fuzz;
}


/**
 * Apply fx on the image.
 *
 * @overload fx(expression, channel = Magick::AllChannels)
 *   @param expression [String] A mathematical expression
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload fx(expression, *channels)
 *   @param expression [String] A mathematical expression
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_fx(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    char *expression;
    VALUE expression_arg;
    ChannelType channels;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There must be exactly 1 remaining argument.
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (0 for 1 or more)");
    }
    else if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    expression_arg = rb_str_new_frozen(rb_string_value(&argv[0]));
    expression = StringValueCStr(expression_arg);
    if (rm_has_file_reference(expression))
    {
        rb_raise(rb_eArgError, "the expression must not name a file with '@'");
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, FxImage, masked, expression, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, FxImageChannel, image, channels, expression, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(expression_arg);

    return rm_image_new(new_image);
}

/**
 * Get the gamma level of the image.
 *
 * @return [Float] the gamma level
 */
VALUE
Image_gamma(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(gamma, dbl);
}

/**
 * Set the gamma level of the image.
 *
 * @param val [Numeric] the gamma level
 * @return [Numeric] the gamma level
 */
VALUE
Image_gamma_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(gamma, dbl);
}


/**
 * Apply gamma to a channel.
 *
 * @overload gamma_channel(gamma, channel = Magick::AllChannels)
 *   @param Values gamma [Numeric] typically range from 0.8 to 2.3. You can also reduce the influence
 *     of a particular channel with a gamma value of 0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload gamma_channel(gamma, *channels)
 *   @param Values gamma [Numeric] typically range from 0.8 to 2.3. You can also reduce the influence
 *     of a particular channel with a gamma value of 0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_gamma_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    double gamma;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There must be exactly one remaining argument.
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "missing gamma argument");
    }
    else if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    gamma = NUM2DBL(argv[0]);
    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, GammaImage, new_image, gamma, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, GammaImageChannel, new_image, channels, gamma);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * gamma-correct an image.
 *
 * @overload gamma_correct(red_gamma, green_gamma = red_gamma, blue_gamma = green_gamma)
 *   @return [Magick::Image] a new image
 */
VALUE
Image_gamma_correct(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double red_gamma, green_gamma, blue_gamma;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:
            red_gamma   = NUM2DBL(argv[0]);
            green_gamma = blue_gamma = red_gamma;
            break;
        case 2:
            red_gamma   = NUM2DBL(argv[0]);
            green_gamma = NUM2DBL(argv[1]);
            blue_gamma  = green_gamma;
            break;
        case 3:
        case 4:
            red_gamma     = NUM2DBL(argv[0]);
            green_gamma   = NUM2DBL(argv[1]);
            blue_gamma    = NUM2DBL(argv[2]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 3)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
#endif

    if ((red_gamma == green_gamma) && (green_gamma == blue_gamma))
    {
#if defined(IMAGEMAGICK_7)
        BEGIN_CHANNEL_MASK(new_image, (ChannelType) (RedChannel | GreenChannel | BlueChannel));
        DECLARE_GVL_CALL(call, GammaImage, new_image, red_gamma, exception);
        call.read(self).destroy(new_image).release(exception).run<void>();
        END_CHANNEL_MASK(new_image);
#else
        DECLARE_GVL_CALL(call, GammaImageChannel, new_image, (ChannelType) (RedChannel | GreenChannel | BlueChannel), red_gamma);
        call.read(self).destroy(new_image).run<void>();
#endif
    }
    else
    {
#if defined(IMAGEMAGICK_7)
        BEGIN_CHANNEL_MASK(new_image, RedChannel);
        DECLARE_GVL_CALL(call1, GammaImage, new_image, red_gamma, exception);
        call1.read(self).destroy(new_image).release(exception).run<void>();
        END_CHANNEL_MASK(new_image);

        BEGIN_CHANNEL_MASK(new_image, GreenChannel);
        DECLARE_GVL_CALL(call2, GammaImage, new_image, green_gamma, exception);
        call2.read(self).destroy(new_image).release(exception).run<void>();
        END_CHANNEL_MASK(new_image);

        BEGIN_CHANNEL_MASK(new_image, BlueChannel);
        DECLARE_GVL_CALL(call3, GammaImage, new_image, blue_gamma, exception);
        call3.read(self).destroy(new_image).release(exception).run<void>();
        END_CHANNEL_MASK(new_image);
#else
        DECLARE_GVL_CALL(call1, GammaImageChannel, new_image, RedChannel, red_gamma);
        call1.read(self).destroy(new_image).run<void>();

        DECLARE_GVL_CALL(call2, GammaImageChannel, new_image, GreenChannel, green_gamma);
        call2.read(self).destroy(new_image).run<void>();

        DECLARE_GVL_CALL(call3, GammaImageChannel, new_image, BlueChannel, blue_gamma);
        call3.read(self).destroy(new_image).run<void>();
#endif
    }

#if defined(IMAGEMAGICK_7)
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Blur the image.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow. For example, a sigma of 30 can take a few seconds on a
 * 640x480 image, while blur_image takes well under a second. A radius of 1.0 or more sets the
 * kernel size instead. A radius much smaller than sigma is faster, but it cuts off the kernel
 * and changes the result.
 *
 * @overload gaussian_blur(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_gaussian_blur(int argc, VALUE *argv, VALUE self)
{
    return effect_image(self, argc, argv, GVL_FUNC(GaussianBlurImage));
}


/**
 * Blur the image on a channel.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow. For example, a sigma of 30 can take a few seconds on a
 * 640x480 image, while blur_channel takes well under a second. A radius of 1.0 or more sets the
 * kernel size instead. A radius much smaller than sigma is faster, but it cuts off the kernel
 * and changes the result.
 *
 * @overload gaussian_blur_channel(radius = 0.0, sigma = 1.0, channel = Magick::AllChannels)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload gaussian_blur_channel(radius = 0.0, sigma = 1.0, *channels)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_gaussian_blur_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    ExceptionInfo *exception;
    double radius = 0.0, sigma = 1.0;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There can be 0, 1, or 2 remaining arguments.
    switch (argc)
    {
        case 2:
            sigma = NUM2DBL(argv[1]);
            /* Fall thru */
        case 1:
            radius = NUM2DBL(argv[0]);
            /* Fall thru */
        case 0:
            break;
        default:
            raise_ChannelType_error(argv[argc-1]);
    }

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, GaussianBlurImage, masked, radius, sigma, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
    rm_check_exception(exception, new_image, DestroyOnError);
#else
    DECLARE_GVL_CALL(call, GaussianBlurImageChannel, image, channels, radius, sigma, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
#endif

    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Get the preferred size of the image when encoding.
 *
 * @return [String] the geometry
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Image_geometry(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(geometry, str);
}


/**
 * Set the preferred size of the image when encoding.
 *
 * @param geometry [Magick::Geometry, String] the geometry
 * @return [Magick::Geometry, String] the given geometry
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Image_geometry_eq(VALUE self, VALUE geometry)
{
    Image *image;
    VALUE geom_str;
    char *geom;

    image = rm_check_frozen(self);

    if (geometry == Qnil)
    {
        magick_free(image->geometry);
        image->geometry = NULL;
        return self;
    }


    geom_str = rb_String(geometry);
    geom = StringValueCStr(geom_str);
    if (!IsGeometry(geom))
    {
        rb_raise(rb_eTypeError, "invalid geometry: %s", geom);
    }
    image = rm_check_frozen(self);
    magick_clone_string(&image->geometry, geom);

    RB_GC_GUARD(geom_str);

    return geometry;
}


#if defined(IMAGEMAGICK_7)
/**
 * Get the color of the pixel at p, rounding each channel to the nearest integer.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param p the pixel
 * @param color the PixelColor to store the color in
 */
static void
get_pixel_color(const Image *image, const Quantum *p, PixelColor *color)
{
    color->red   = floor(GetPixelRed(image, p) + 0.5);
    color->green = floor(GetPixelGreen(image, p) + 0.5);
    color->blue  = floor(GetPixelBlue(image, p) + 0.5);
    color->alpha = floor(GetPixelAlpha(image, p) + 0.5);
    color->black = floor(GetPixelBlack(image, p) + 0.5);
}
#else
/**
 * Return whether the index channel of the image holds black. It holds the
 * colormap index of a PseudoClass image.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return true if the index channel holds black
 */
static bool
index_is_black(const Image *image)
{
    return image->colorspace == CMYKColorspace && image->storage_class == DirectClass;
}


/**
 * Create a Magick::Pixel from a PixelPacket and the black value.
 *
 * No Ruby usage (internal function)
 *
 * @param color the PixelPacket
 * @param black the black value, or 0 unless index_is_black
 * @return a new Magick::Pixel object
 */
static VALUE
pixel_from_packet(const PixelPacket *color, IndexPacket black)
{
    MagickPixel mpp;

    mpp.red = GetPixelRed(color);
    mpp.green = GetPixelGreen(color);
    mpp.blue = GetPixelBlue(color);
    mpp.opacity = GetPixelOpacity(color);
    mpp.index = black;
    return Pixel_from_MagickPixel(&mpp);
}
#endif


typedef struct
{
    Image *image;
    CacheView *view;
#if defined(IMAGEMAGICK_7)
    const Quantum *pixels;
#else
    const PixelPacket *pixels;
#endif
    long size;
} get_pixels_args_t;


static VALUE
pixels_to_ary(VALUE arg)
{
    get_pixels_args_t *args = (get_pixels_args_t *)arg;
    Image *image = args->image;
    VALUE pixel_ary;
    long n;
#if defined(IMAGEMAGICK_7)
    const Quantum *pixels = args->pixels;
#else
    const PixelPacket *pixels = args->pixels;
    const IndexPacket *indexes = index_is_black(image) ? GetCacheViewVirtualIndexQueue(args->view) : NULL;
#endif

    pixel_ary = rb_ary_new2(args->size);

    // Convert the PixelPackets to Magick::Pixel objects
    for (n = 0; n < args->size; n++)
    {
#if defined(IMAGEMAGICK_7)
        PixelColor color;
        get_pixel_color(image, pixels, &color);
        rb_ary_store(pixel_ary, n, Pixel_from_PixelColor(&color));

        pixels += GetPixelChannels(image);
#else
        rb_ary_store(pixel_ary, n, pixel_from_packet(pixels, indexes ? GetPixelIndex(indexes + n) : 0));
        pixels++;
#endif
    }

    RB_GC_GUARD(pixel_ary);

    return pixel_ary;
}


static VALUE
destroy_view_ensure(VALUE view)
{
    DestroyCacheView((CacheView *)view);
    return Qnil;
}


/**
 * Gets the pixels from the specified rectangle within the image.
 *
 * @param x_arg [Numeric] x position of start of region
 * @param y_arg [Numeric] y position of start of region
 * @param cols_arg [Numeric] width of region
 * @param rows_arg [Numeric] height of region
 * @return [Array<Magick::Pixel>] An array of Magick::Pixel objects corresponding to the pixels in the rectangle
 *   defined by the geometry parameters.
 * @see Image#store_pixels
 */
VALUE
Image_get_pixels(VALUE self, VALUE x_arg, VALUE y_arg, VALUE cols_arg, VALUE rows_arg)
{
    Image *image;
    ExceptionInfo *exception;
    long x, y, columns, rows;
    get_pixels_args_t args;
#if defined(IMAGEMAGICK_7)
    const Quantum *pixels;
#else
    const PixelPacket *pixels;
#endif

    image = rm_check_readable(self);
    x       = NUM2LONG(x_arg);
    y       = NUM2LONG(y_arg);
    columns = NUM2LONG(cols_arg);
    rows    = NUM2LONG(rows_arg);

    image = rm_check_readable(self);
    check_pixel_geometry(image, x, y, columns, rows);

    // Cast AcquireImagePixels to get rid of the const qualifier. We're not going
    // to change the pixels but I don't want to make "pixels" const.
    exception = AcquireExceptionInfo();
    CacheView *view = AcquireVirtualCacheView(image, exception);
    DECLARE_GVL_CALL(call, GetCacheViewVirtualPixels, view, x, y, (size_t)columns, (size_t)rows, exception);
    pixels = call.cleanup(destroy_cache_view, view).release(exception).keep_thread().run<decltype(pixels)>();
    check_cache_view_exception(view, exception);

    DestroyExceptionInfo(exception);

    // If the function failed, return a 0-length array.
    if (!pixels)
    {
        DestroyCacheView(view);
        return rb_ary_new();
    }

    args.image = image;
    args.view = view;
    args.pixels = pixels;
    args.size = columns * rows;
    return rb_ensure(pixels_to_ary, (VALUE)&args, destroy_view_ensure, (VALUE)view);
}


/**
 * Run a function testing whether this image has an attribute.
 *
 * No Ruby usage (internal function)
 *
 * @param self this object
 * @param attr_test the attribute testing function
 * @return the result of attr_test.
 */
static VALUE
has_attribute(VALUE self, MagickBooleanType (attr_test)(const Image *, ExceptionInfo *))
{
    Image *image;
    ExceptionInfo *exception;
    MagickBooleanType r;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    r = (attr_test)(image, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);

    return r ? Qtrue : Qfalse;
}


#if defined(IMAGEMAGICK_7)
/**
 * Run a function testing whether this image has an attribute.
 *
 * No Ruby usage (internal function)
 *
 * @param self this object
 * @param attr_test the attribute testing function
 * @return the result of attr_test.
 */
static VALUE
has_image_attribute(VALUE self, MagickBooleanType (attr_test)(const Image *))
{
    Image *image;
    MagickBooleanType r;

    image = rm_check_readable(self);
    r = (attr_test)(image);

    return r ? Qtrue : Qfalse;
}
#endif

static MagickBooleanType
Image_is_gray_colorspace_type(const Image *image, ExceptionInfo *exception)
{
    ColorspaceType colorspace = GetImageColorspaceType(image, exception);
    return (colorspace == GRAYColorspace || colorspace == LinearGRAYColorspace) ? MagickTrue : MagickFalse;
}


/**
 * Return true if all the pixels in the image have the same red, green, and blue intensities.
 *
 * @return [Boolean] true if image is gray, false otherwise
 */
VALUE
Image_gray_q(VALUE self)
{
    return has_attribute(self, Image_is_gray_colorspace_type);
}


/**
 * Return true if has 1024 unique colors or less.
 *
 * @return [Boolean] true if image has <= 1024 unique colors
 */
VALUE
Image_histogram_q(VALUE self)
{
    return has_attribute(self, IsHistogramImage);
}


/**
 * Implode the image by the specified percentage.
 *
 * @overload implode(amount = 0.50)
 *   @param amount [Numeric] Increasing the absolute value of the argument increases the effect.
 *     The value may be positive for implosion, or negative for explosion. The default is 0.50.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_implode(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double amount = 0.50;
    ExceptionInfo *exception;

    switch (argc)
    {
        case 1:
            amount = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, ImplodeImage, image, amount, image->interpolate, exception);
#else
    DECLARE_GVL_CALL(call, ImplodeImage, image, amount, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Convert a channel value from the array of Image#import_pixels to a Quantum.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - A value outside 0 to QuantumRange, or NaN, is clamped, while a value in
 *     the range is truncated. With HDRI the value is kept as is.
 *
 * @param value the channel value
 * @return the Quantum
 */
static Quantum
import_quantum(double value)
{
#if defined(MAGICKCORE_HDRI_SUPPORT)
    return (Quantum) value;
#else
    if (!(value > 0.0))
    {
        return 0;
    }
    if (value >= QuantumRange)
    {
        return QuantumRange;
    }
    return (Quantum) value;
#endif
}


typedef struct
{
    VALUE self;
    long x_off;
    long y_off;
    long cols;
    long rows;
    VALUE pixel_ary;
    size_t npixels;
    Quantum *pixels;
    double *fpixels;
} import_pixels_args_t;


/**
 * Convert the elements of a pixel array for Image#import_pixels, get the image
 * again, and check that the rectangle lies inside it.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the import_pixels_args_t, with either pixels or fpixels to fill
 * @return the image
 * @throw RangeError if the rectangle is not inside the image
 */
static VALUE
convert_pixel_array(VALUE arg)
{
    import_pixels_args_t *args = (import_pixels_args_t *)arg;

    for (size_t n = 0; n < args->npixels; n++)
    {
        VALUE element = rb_ary_entry(args->pixel_ary, n);
        if (!rm_check_num2dbl(element))
        {
            rb_raise(rb_eTypeError, "type mismatch: %s given", rb_class2name(CLASS_OF(element)));
        }
        if (args->fpixels)
        {
            args->fpixels[n] = NUM2DBL(element);
        }
        else
        {
            args->pixels[n] = import_quantum(NUM2DBL(element));
        }
    }

    Image *image = rm_check_frozen(args->self);
    check_pixel_geometry(image, args->x_off, args->y_off, args->cols, args->rows);
    return (VALUE)image;
}


/**
 * Store image pixel data from an array or a string.
 *
 * @overload import_pixels(x, y, columns, rows, map, pixels, type = Magick::CharPixel)
 *   @param x [Numeric] The x-offset of the rectangle to be replaced.
 *   @param y [Numeric] The y-offset of the rectangle to be replaced.
 *   @param columns [Numeric] The number of columns in the rectangle.
 *   @param rows [Numeric] The number of rows in the rectangle.
 *   @param map [String] This string reflects the expected ordering of the pixel array.
 *   @param pixels [Array<Numeric>, String] An array of pixels, or a string of binary pixel data.
 *     The number of pixels in the array must be the same as the number
 *     of pixels in the rectangle, that is, rows*columns. The values in the array must be in the
 *     range 0 to QuantumRange, or 0.0 to 1.0 if type is DoublePixel or FloatPixel.
 *   @param type [Magick::StorageType] A StorageType value that specifies the C datatype of the
 *     pixel data in the string. For an array, only DoublePixel and FloatPixel have an effect.
 *   @return [Magick::Image] self
 *   @see Image#export_pixels
 */
VALUE
Image_import_pixels(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    long x_off, y_off;
    long cols, rows;
    size_t npixels;
    size_t buffer_l;
    char *map;
    VALUE pixel_arg, pixel_ary, map_arg;
    StorageType stg_type = CharPixel;
    size_t type_sz, map_l;
    VALUE pixel_buffer = Qnil;
    PixelBufferStack stack;
    void *buffer;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

    switch (argc)
    {
        case 7:
            VALUE_TO_ENUM(argv[6], stg_type, StorageType);
        case 6:
            x_off = NUM2LONG(argv[0]);
            y_off = NUM2LONG(argv[1]);
            cols = NUM2LONG(argv[2]);
            rows = NUM2LONG(argv[3]);
            map_arg = rb_str_new_frozen(StringValue(argv[4]));
            map = StringValueCStr(map_arg);
            pixel_arg = argv[5];
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 6 or 7)", argc);
            break;
    }

    if (cols == 0 || rows == 0)
    {
        rb_raise(rb_eArgError, "invalid import geometry");
    }
    // Converting the arguments or the pixels can run Ruby code that replaces
    // the image, so get it again here and check again after the conversion.
    image = rm_check_frozen(self);
    check_pixel_geometry(image, x_off, y_off, cols, rows);

    map_l = strlen(map);
    if (map_l == 0)
    {
        rb_raise(rb_eArgError, "map must not be empty");
    }
    npixels = pixel_buffer_count((size_t)cols, (size_t)rows, map_l);

    // Assume that any object that responds to :to_str is a string buffer containing
    // binary pixel data.
    if (rb_respond_to(pixel_arg, rb_intern("to_str")))
    {
        pixel_arg = rb_str_new_frozen(StringValue(pixel_arg));
        buffer = (void *)rm_str2cstr(&pixel_arg, &buffer_l);
        switch (stg_type)
        {
            case CharPixel:
                type_sz = 1;
                break;
            case ShortPixel:
                type_sz = sizeof(unsigned short);
                break;
            case LongPixel:
                type_sz = sizeof(unsigned int);
                break;
            case DoublePixel:
                type_sz = sizeof(double);
                break;
            case FloatPixel:
                type_sz = sizeof(float);
                break;
            case QuantumPixel:
                type_sz = sizeof(Quantum);
                break;
            default:
                rb_raise(rb_eArgError, "unsupported storage type %s", StorageType_name(stg_type));
                break;
        }

        if (buffer_l % type_sz != 0)
        {
            rb_raise(rb_eArgError, "pixel buffer must be an exact multiple of the storage type size");
        }
        if ((buffer_l / type_sz) % map_l != 0)
        {
            rb_raise(rb_eArgError, "pixel buffer must contain an exact multiple of the map length");
        }
        if (buffer_l / type_sz < npixels)
        {
            rb_raise(rb_eArgError, "pixel buffer too small (need %" RMIuSIZE " channel values, got %" RMIuSIZE ")",
                     npixels, buffer_l/type_sz);
        }

        image = rm_check_frozen(self);
        check_pixel_geometry(image, x_off, y_off, cols, rows);
    }
    // Otherwise convert the argument to an array and convert the array elements
    // to binary pixel data.
    else
    {
        // rb_Array converts an object that is not an array to an array if possible,
        // and raises TypeError if it can't. It usually is possible.
        pixel_ary = rb_Array(pixel_arg);

        if (RARRAY_LEN(pixel_ary) % map_l != 0)
        {
            rb_raise(rb_eArgError, "pixel array must contain an exact multiple of the map length");
        }
        if ((size_t)RARRAY_LEN(pixel_ary) < npixels)
        {
            rb_raise(rb_eArgError, "pixel array too small (need %" RMIuSIZE " elements, got %ld)",
                     npixels, RARRAY_LEN(pixel_ary));
        }

        import_pixels_args_t args = { self, x_off, y_off, cols, rows, pixel_ary, npixels, NULL, NULL };
        int state;

        if (stg_type == DoublePixel || stg_type == FloatPixel)
        {
            stg_type = DoublePixel;
            pixel_buffer = pixel_buffer_new(npixels, stg_type, &stack, &buffer);
            args.fpixels = (double *)buffer;
        }
        else
        {
            stg_type = QuantumPixel;
            pixel_buffer = pixel_buffer_new(npixels, stg_type, &stack, &buffer);
            args.pixels = (Quantum *)buffer;
        }

        image = (Image *)rb_protect(convert_pixel_array, (VALUE)&args, &state);
        if (state)
        {
            pixel_buffer_release(pixel_buffer);
            rb_jump_tag(state);
        }
    }


#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ImportImagePixels, image, x_off, y_off, (size_t)cols, (size_t)rows, map, stg_type, buffer, exception);
    okay = call.update(self).cleanup(pixel_buffer_cleanup, (void *)pixel_buffer).release(exception).run<MagickBooleanType>();
#else
    DECLARE_GVL_CALL(call, ImportImagePixels, image, x_off, y_off, (size_t)cols, (size_t)rows, map, stg_type, buffer);
    okay = call.update(self).cleanup(pixel_buffer_cleanup, (void *)pixel_buffer).run<MagickBooleanType>();
#endif

    // Free pixel array before checking for errors.
    pixel_buffer_release(pixel_buffer);

    if (!okay)
    {
#if defined(IMAGEMAGICK_7)
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
#else
        rm_check_image_exception(image, RetainOnError);
#endif
        // Shouldn't get here...
        rm_magick_error("ImportImagePixels failed with no explanation.");
    }
#if defined(IMAGEMAGICK_7)
    DestroyExceptionInfo(exception);
#endif

    RB_GC_GUARD(pixel_arg);
    RB_GC_GUARD(pixel_ary);
    RB_GC_GUARD(pixel_buffer);
    RB_GC_GUARD(map_arg);

    return self;
}


/**
 * Append formatted text to the buffer used by build_inspect_string.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - vsnprintf returns the length of the untruncated text, so only the bytes
 *     that actually fit are counted. The returned offset never exceeds len-1,
 *     so once the buffer is full later appends add nothing to it.
 *
 * @param buffer buffer for the output string
 * @param len length of buffer
 * @param x # bytes used in buffer, at most len-1
 * @param format printf-style format string
 * @return the new # bytes used in buffer, at most len-1
 * @see build_inspect_string
 */
static int
append_inspect_string(char *buffer, size_t len, int x, const char *format, ...)
{
    va_list args;
    int n;

    va_start(args, format);
    n = vsnprintf(buffer+x, len-x, format, args);
    va_end(args);

    if (n > 0)
    {
        x += (int)min((size_t)n, len-1-x);
    }

    return x;
}


/**
 * Override Object#inspect - return a string description of the image.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - This is essentially the IdentifyImage except the description is built in
 *     a char buffer instead of being written to a file.
 *
 * @param image the image to inspect
 * @param buffer buffer for the output string
 * @param len length of buffer
 * @see Image_inspect
 */
static void
build_inspect_string(Image *image, char *buffer, size_t len)
{
    unsigned long quantum_depth;
    int x = 0;                  // # bytes used in buffer

    // Print magick filename if different from current filename.
    if (*image->magick_filename != '\0' && strcmp(image->magick_filename, image->filename) != 0)
    {
        x = append_inspect_string(buffer, len, x, "%.1024s=>", image->magick_filename);
    }
    // Print current filename.
    x = append_inspect_string(buffer, len, x, "%.1024s", image->filename);
    // Print scene number.
    if ((GetPreviousImageInList(image) != NULL) && (GetNextImageInList(image) != NULL) && image->scene > 0)
    {
        x = append_inspect_string(buffer, len, x, "[%" RMIuSIZE "]", image->scene);
    }
    // Print format
    x = append_inspect_string(buffer, len, x, " %s ", image->magick);

    // Print magick columnsXrows if different from current.
    if (image->magick_columns != 0 || image->magick_rows != 0)
    {
        if (image->magick_columns != image->columns || image->magick_rows != image->rows)
        {
            x = append_inspect_string(buffer, len, x, "%" RMIuSIZE "x%" RMIuSIZE "=>", image->magick_columns, image->magick_rows);
        }
    }

    x = append_inspect_string(buffer, len, x, "%" RMIuSIZE "x%" RMIuSIZE " ", image->columns, image->rows);

    // Print current columnsXrows
    if (   image->page.width != 0 || image->page.height != 0
           || image->page.x != 0     || image->page.y != 0)
    {
        x = append_inspect_string(buffer, len, x, "%" RMIuSIZE "x%" RMIuSIZE "+%" RMIdSIZE "+%" RMIdSIZE " ",
                                  image->page.width, image->page.height,
                                  image->page.x, image->page.y);
    }

    if (image->storage_class == DirectClass)
    {
        x = append_inspect_string(buffer, len, x, "DirectClass ");
        if (image->total_colors != 0)
        {
            if (image->total_colors >= (unsigned long)(1 << 24))
            {
                x = append_inspect_string(buffer, len, x, "%" RMIuSIZE "mc ", image->total_colors/1024/1024);
            }
            else
            {
                if (image->total_colors >= (unsigned long)(1 << 16))
                {
                    x = append_inspect_string(buffer, len, x, "%" RMIuSIZE "kc ", image->total_colors/1024);
                }
                else
                {
                    x = append_inspect_string(buffer, len, x, "%" RMIuSIZE "c ", image->total_colors);
                }
            }
        }
    }
    else
    {
        // Cast `image->colors' to long to suppress gcc warnings when
        // building with GM. GM defines that field as an unsigned int.
        if (image->total_colors <= image->colors)
        {
            x = append_inspect_string(buffer, len, x, "PseudoClass %ldc ", (long) image->colors);
        }
        else
        {
            x = append_inspect_string(buffer, len, x, "PseudoClass %" RMIuSIZE "=>%" RMIuSIZE "c ", image->total_colors, image->colors);
            if (image->error.mean_error_per_pixel != 0.0)
            {
                x = append_inspect_string(buffer, len, x, "%ld/%.6f/%.6fdb ",
                                          (long) (image->error.mean_error_per_pixel+0.5),
                                          image->error.normalized_mean_error,
                                          image->error.normalized_maximum_error);
            }
        }
    }

    // Print bit depth
    quantum_depth = GetImageQuantumDepth(image, MagickTrue);
    x = append_inspect_string(buffer, len, x, "%lu-bit", quantum_depth);

    // Print blob info if appropriate.
    if (GetBlobSize(image) != 0)
    {
        if (GetBlobSize(image) >= (1 << 24))
        {
            x = append_inspect_string(buffer, len, x, " %lumb", (unsigned long) (GetBlobSize(image)/1024/1024));
        }
        else if (GetBlobSize(image) >= 1024)
        {
            x = append_inspect_string(buffer, len, x, " %lukb", (unsigned long) (GetBlobSize(image)/1024));
        }
        else
        {
            x = append_inspect_string(buffer, len, x, " %lub", (unsigned long) GetBlobSize(image));
        }
    }


    if (len-1-x > 6)
    {
        size_t value_l;
        const char *value = GetImageArtifact(image, "user");
        if (value)
        {
            strcpy(buffer+x, " user:");
            x += 6;
            value_l = len - x - 1;
            value_l = min(rm_strnlen_s(value, MaxTextExtent), value_l);
            memcpy(buffer+x, value, value_l);
            x += value_l;
        }
    }

    assert(x < (int)len);
    buffer[x] = '\0';

    return;
}


/**
 * Override {Object#inspect} - return a string description of the image.
 *
 * @return [String] the string
 */
VALUE
Image_inspect(VALUE self)
{
    Image *image;
    char buffer[MaxTextExtent];          // image description buffer

    image = rm_image_get(self);
    if (!image)
    {
        return rb_str_new2("#<Magick::Image: (destroyed)>");
    }
    build_inspect_string(image, buffer, sizeof(buffer));
    return rb_str_new2(buffer);
}


/**
 * Get the type of interlacing scheme (default NoInterlace).
 * This option is used to specify the type of interlacing scheme for raw image formats such as RGB
 * or YUV.
 * NoInterlace means do not interlace, LineInterlace uses scanline interlacing, and PlaneInterlace
 * uses plane interlacing. PartitionInterlace is like PlaneInterlace except the different planes are
 * saved to individual files (e.g. image.R, image.G, and image.B).
 *
 * @return [Magick::InterlaceType] the interlace
 */
VALUE
Image_interlace(VALUE self)
{
    Image *image = rm_check_readable(self);
    return InterlaceType_find(image->interlace);
}


/**
 * Set the type of interlacing scheme.
 *
 * @param interlace [Magick::InterlaceType] the interlace
 * @return [Magick::InterlaceType] the given value
 */
VALUE
Image_interlace_eq(VALUE self, VALUE interlace)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(interlace, image->interlace, InterlaceType);
    return interlace;
}


/**
 * Return the IPTC profile as a String.
 *
 * @return [String, nil] the IPTC profile if it exists, otherwise nil
 */
VALUE
Image_iptc_profile(VALUE self)
{
    Image *image;
    const StringInfo *profile;

    image = rm_check_readable(self);
    profile = GetImageProfile(image, "iptc");
    if (!profile)
    {
        return Qnil;
    }

    return rb_str_new((char *)profile->datum, (long)profile->length);

}



/**
 * Set the IPTC profile. The argument is a string.
 *
 * @param profile [String, nil] the IPTC profile
 * @return [String, nil] the given profile
 */
VALUE
Image_iptc_profile_eq(VALUE self, VALUE profile)
{
    Image_delete_profile(self, rb_str_new2("iptc"));
    if (profile != Qnil)
    {
        set_profile(self, "iptc", profile);
    }
    return profile;
}


/*
 *  These are undocumented methods. The writer is
 *  called only by Image#iterations=.
 *  The reader is only used by the unit tests!
 */
VALUE
Image_iterations(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(iterations, int);
}
VALUE
Image_iterations_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(iterations, int);
}

/**
 * Adjusts the levels of an image by scaling the colors falling between specified white and black
 * points to the full available quantum range.
 *
 * @overload level2(black_point = 0.0, white_point = Magick::QuantumRange - black_point, gamma = 1.0)
 *   @param black_point [Numeric] A black point level in the range 0 - QuantumRange.
 *   @param white_point [Numeric] A white point level in the range 0..QuantumRange.
 *   @param gamma [Numeric] A gamma correction in the range 0.0 - 10.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_level2(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double black_point = 0.0, gamma_val = 1.0, white_point = (double)QuantumRange;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#else
    char level[50];
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 0:             // take all the defaults
            break;
        case 1:
            black_point = NUM2DBL(argv[0]);
            white_point = QuantumRange - black_point;
            break;
        case 2:
            black_point = NUM2DBL(argv[0]);
            white_point = NUM2DBL(argv[1]);
            break;
        case 3:
            black_point = NUM2DBL(argv[0]);
            white_point = NUM2DBL(argv[1]);
            gamma_val   = NUM2DBL(argv[2]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 3)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, LevelImage, new_image, black_point, white_point, gamma_val, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    snprintf(level, sizeof(level), "%gx%g+%g", black_point, white_point, gamma_val);
    DECLARE_GVL_CALL(call, LevelImage, new_image, level);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Similar to {Image#level2} but applies to a single channel only.
 *
 * @overload level_channel(aChannelType, black = 0.0, white = Magick::QuantumRange - black, gamma = 1.0)
 *   @param aChannelType [Magick::ChannelType] A ChannelType value.
 *   @param black [Numeric] A black point level in the range 0..QuantumRange.
 *   @param white [Numeric] A white point level in the range 0..QuantumRange.
 *   @param gamma [Numeric] A gamma correction. Unlike with {Image#level}, a value greater than 10.0 is
 *     used as given.
 *   @return [Magick::Image] a new image
 *   @see Image#level2
 */
VALUE
Image_level_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double black_point = 0.0, gamma_val = 1.0, white_point = (double)QuantumRange;
    ChannelType channel;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:             // take all the defaults
            break;
        case 2:
            black_point = NUM2DBL(argv[1]);
            white_point = QuantumRange - black_point;
            break;
        case 3:
            black_point = NUM2DBL(argv[1]);
            white_point = NUM2DBL(argv[2]);
            break;
        case 4:
            black_point = NUM2DBL(argv[1]);
            white_point = NUM2DBL(argv[2]);
            gamma_val   = NUM2DBL(argv[3]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 4)", argc);
            break;
    }

    VALUE_TO_ENUM(argv[0], channel, ChannelType);

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channel);
    DECLARE_GVL_CALL(call, LevelImage, new_image, black_point, white_point, gamma_val, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, LevelImageChannel, new_image, channel, black_point, white_point, gamma_val);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * When invert is true, black and white will be mapped to the black_color and white_color colors,
 * compressing all other colors linearly. When invert is false, the black_color and white_color
 * colors will be mapped to black and white, stretching all other colors linearly.
 *
 * @overload level_colors(black_color = "black", white_color = "white", invert = true, channel = Magick::AllChannels)
 *   @param black_color [Magick::Pixel, String] The color that black is mapped to, or that is
 *     mapped to black when invert is false
 *   @param white_color [Magick::Pixel, String] The color that white is mapped to, or that is
 *     mapped to white when invert is false
 *   @param invert See the description above
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload level_colors(black_color = "black", white_color = "white", invert = true, *channels)
 *   @param black_color [Magick::Pixel, String] The color that black is mapped to, or that is
 *     mapped to black when invert is false
 *   @param white_color [Magick::Pixel, String] The color that white is mapped to, or that is
 *     mapped to white when invert is false
 *   @param invert See the description above
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_level_colors(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickPixel black_color, white_color;
    ChannelType channels;
    MagickBooleanType invert = MagickTrue;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    rm_init_magickpixel(image, &white_color);
    rm_init_magickpixel(image, &black_color);

    switch (argc)
    {
        case 3:
            invert = (MagickBooleanType)RTEST(argv[2]);

        case 2:
            Color_to_MagickPixel(image, &white_color, argv[1]);
            image = rm_check_readable(self);
            Color_to_MagickPixel(image, &black_color, argv[0]);
            break;

        case 1:
            rm_set_magickpixel(&white_color, "white");
            Color_to_MagickPixel(image, &black_color, argv[0]);
            break;

        case 0:
            rm_set_magickpixel(&white_color, "white");
            rm_set_magickpixel(&black_color, "black");
            break;

        default:
            raise_ChannelType_error(argv[argc-1]);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, LevelImageColors, new_image, &black_color, &white_color, invert, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, LevelColorsImageChannel, new_image, channels, &black_color, &white_color, invert);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif
    if (!okay)
    {
        DestroyImage(new_image);
        rb_raise(rb_eRuntimeError, "LevelImageColors failed for unknown reason.");
    }

    return rm_image_new(new_image);
}



/**
 * Maps black and white to the specified points. The reverse of {Image#level_channel}.
 *
 * @overload levelize_channel(black_point, white_point = Magick::QuantumRange - black_point, gamma = 1.0, channel = Magick::AllChannels)
 *   @param black [Numeric] A black point level in the range 0..QuantumRange.
 *   @param white [Numeric] A white point level in the range 0..QuantumRange.
 *   @param gamma [Numeric] A gamma correction in the range 0.0 - 10.0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload levelize_channel(black_point, white_point = Magick::QuantumRange - black_point, gamma = 1.0, *channels)
 *   @param black [Numeric] A black point level in the range 0..QuantumRange.
 *   @param white [Numeric] A white point level in the range 0..QuantumRange.
 *   @param gamma [Numeric] A gamma correction in the range 0.0 - 10.0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_levelize_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    double black_point, white_point;
    double gamma = 1.0;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 3)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    switch (argc)
    {
        case 3:
            gamma = NUM2DBL(argv[2]);
        case 2:
            white_point = NUM2DBL(argv[1]);
            black_point = NUM2DBL(argv[0]);
            break;
        case 1:
            black_point = NUM2DBL(argv[0]);
            white_point = QuantumRange - black_point;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or more)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, LevelizeImage, new_image, black_point, white_point, gamma, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, LevelizeImageChannel, new_image, channels, black_point, white_point, gamma);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    if (!okay)
    {
        DestroyImage(new_image);
        rb_raise(rb_eRuntimeError, "LevelizeImageChannel failed for unknown reason.");
    }
    return rm_image_new(new_image);
}


/**
 * Linear with saturation stretch.
 *
 * @overload linear_stretch(black_point, white_point = pixels - black_point)
 *   @param black_point [Numeric, String] black out at most this many pixels.
 *     Specify an absolute number of pixels as a numeric value, or a percentage as a string in the
 *     form 'NN%'.
 *   @param white_point [Numeric, String] burn at most this many pixels.
 *     Specify an absolute number of pixels as a numeric value, or a percentage as a string in the
 *     form 'NN%'.
 *     This argument is optional. If not specified the default is `(columns * rows) - black_point`.
 *   @return [Magick::Image] a new image
 *   @see Image#contrast_stretch_channel
 */
VALUE
Image_linear_stretch(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double black_point, white_point;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    get_black_white_point(image, argc, argv, &black_point, &white_point);
    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, LinearStretchImage, new_image, black_point, white_point, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, LinearStretchImage, new_image, black_point, white_point);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


#if defined(IMAGEMAGICK_7) && defined(MAGICKCORE_LQR_DELEGATE) && defined(MAGICKCORE_HDRI_SUPPORT)
// liblqr computes the brightness of a pixel as color * black * alpha.
struct brightness_factors_t
{
    double value[3];
    double magnitude[3];
};

// The range of the brightness of some pixels.
struct brightness_range_t
{
    double low = INFINITY;
    double high = -INFINITY;
    double magnitude = 0.0;

    // Add two pixels and every mix of them.
    void add(const brightness_factors_t &p, const brightness_factors_t &q)
    {
        for (int corner = 0; corner < 8; corner++)
        {
            const double brightness = (corner & 1 ? p : q).value[0] * (corner & 2 ? p : q).value[1] * (corner & 4 ? p : q).value[2];
            low = min(low, brightness);
            high = max(high, brightness);
        }
        magnitude = max(magnitude, max(p.magnitude[0], q.magnitude[0]) * max(p.magnitude[1], q.magnitude[1]) * max(p.magnitude[2], q.magnitude[2]));
    }

    // The most that a pixel adds to the sum of a seam. liblqr rounds the channels
    // to floats, which matters if large values cancel each other out. It also
    // rounds each sum, by up to 16 near 2**29.
    double cost() const
    {
        return high - low + magnitude * 64.0 * FLT_EPSILON + 16.0;
    }
};


/**
 * Check whether all pixels are so small that liblqr can carve them in any case. This is much
 * faster than check_carvable_pixels, and enough for most images.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param length the longest seam
 * @param view the view of the image
 * @param exception the exception
 * @return true if the pixels are small enough
 */
static bool
has_small_pixels(const Image *image, const size_t length, const CacheView *view, ExceptionInfo *exception)
{
    // The brightness is a product of three factors of up to 1 + limit. The
    // differences along a seam then add up to 2e8 at most.
    const Quantum limit = (Quantum)(QuantumRange * (std::cbrt(1e8 / (double)length) - 1.0));

    for (size_t y = 0; y < image->rows; y++)
    {
        const Quantum *p = GetCacheViewVirtualPixels(view, 0, (ssize_t)y, image->columns, 1, exception);
        if (!p)
        {
            return false;
        }
        bool small = true;
        for (size_t i = 0; i < image->columns * GetPixelChannels(image); i++)
        {
            small &= p[i] <= limit && p[i] >= -limit;
        }
        if (!small)
        {
            return false;
        }
    }

    return true;
}


/**
 * Check whether liblqr can carve the pixels. It adds up the differences in brightness along a
 * seam, and only supports sums below 2**29.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param columns the desired width
 * @param rows the desired height
 * @param exception the exception
 * @return MagickFalse if a pixel cannot be read, or if the values are too large
 */
static MagickBooleanType
check_carvable_pixels(const Image *image, const size_t columns, const size_t rows, ExceptionInfo *exception)
{
    // liblqr takes the type of the image from the number of channels: 2 and 4
    // are gray and RGB with alpha, and 5 is CMYKA.
    const size_t channels = GetPixelChannels(image);
    const bool has_black = channels == 5;
    const bool has_alpha = channels == 2 || channels == 4 || has_black;
    const size_t colors = has_black ? 3 : channels - (has_alpha ? 1 : 0);

    // Enlarging inserts the mean of two neighbors. liblqr uses such pixels if it
    // carves again: to enlarge a side to twice its size or more, or for the rows.
    const bool mixes_for_width = columns / 2 >= image->columns;
    const bool mixes_for_height = columns > image->columns;
    const bool mixes_rows = rows / 2 >= image->rows;

    CacheView *view = AcquireVirtualCacheView(image, exception);
    if (has_small_pixels(image, max(image->rows, columns), view, exception))
    {
        DestroyCacheView(view);
        return MagickTrue;
    }

    double width_sum = 0.0;
    brightness_range_t range;
    brightness_factors_t low = { { INFINITY, INFINITY, INFINITY }, { 0.0, 0.0, 0.0 } };
    brightness_factors_t high = { { -INFINITY, -INFINITY, -INFINITY }, { 0.0, 0.0, 0.0 } };
    bool finite = true;

    for (size_t y = 0; finite && y < image->rows; y++)
    {
        const Quantum *p = GetCacheViewVirtualPixels(view, 0, (ssize_t)y, image->columns, 1, exception);
        if (!p)
        {
            DestroyCacheView(view);
            return MagickFalse;
        }

        brightness_range_t row;
        brightness_factors_t previous;
        for (size_t x = 0; x < image->columns; x++, p += channels)
        {
            // liblqr adds up the channels of two pixels as floats, and the sum must
            // be finite. The comparison is false for NaN, which max() may drop.
            for (size_t i = 0; i < channels; i++)
            {
                finite = finite && std::fabs(QuantumScale * (double)p[i]) < FLT_MAX / 2.0;
            }

            brightness_factors_t pixel = { { 0.0, 1.0, 1.0 }, { 0.0, 1.0, 1.0 } };
            for (size_t i = 0; i < colors; i++)
            {
                const double color = (float)(QuantumScale * (double)p[i]);
                pixel.value[0] += color / (double)colors;
                pixel.magnitude[0] = max(pixel.magnitude[0], std::fabs(color));
            }
            if (has_black)
            {
                const double black = (float)(QuantumScale * (double)p[3]);
                pixel.value[0] = 1.0 - pixel.value[0];
                pixel.magnitude[0] += 1.0;
                pixel.value[1] = 1.0 - black;
                pixel.magnitude[1] = 1.0 + std::fabs(black);
            }
            if (has_alpha)
            {
                pixel.value[2] = (float)(QuantumScale * (double)p[channels - 1]);
                pixel.magnitude[2] = std::fabs(pixel.value[2]);
            }

            for (int i = 0; i < 3; i++)
            {
                low.value[i] = min(low.value[i], pixel.value[i]);
                high.value[i] = max(high.value[i], pixel.value[i]);
                high.magnitude[i] = max(high.magnitude[i], pixel.magnitude[i]);
            }
            row.add(pixel, mixes_for_width && x > 0 ? previous : pixel);
            range.add(pixel, mixes_for_height && x > 0 ? previous : pixel);
            previous = pixel;
        }
        width_sum += row.cost();
    }
    DestroyCacheView(view);

    if (mixes_rows)
    {
        range.add(low, high);
    }

    // A seam has a pixel in every row to change the width, and then one in every
    // column to change the height.
    const double height_sum = range.cost() * (double)columns;
    if (!finite || (columns != image->columns && !(width_sum < 5e8)) || (rows != image->rows && !(height_sum < 5e8)))
    {
        ThrowMagickException(exception, GetMagickModule(), ImageError,
                             "pixel value is too large for liquid rescale", "`%s'", image->filename);
        return MagickFalse;
    }

    return MagickTrue;
}
#endif


/**
 * Rescale an image with seam carving.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param columns the desired width
 * @param rows the desired height
 * @param delta_x the maximum seam transversal step
 * @param rigidity the bias for non-straight seams
 * @param exception the exception
 * @return a new image
 */
static Image *
liquid_rescale_image(const Image *image, const size_t columns, const size_t rows, const double delta_x,
                     const double rigidity, ExceptionInfo *exception)
{
#if defined(MAGICKCORE_LQR_DELEGATE)
    // ImageMagick uses liblqr only for these sizes.
    if (columns > 2 && rows > 2 && (columns != image->columns || rows != image->rows))
    {
        // liblqr reads out of bounds for an image of one column or row.
        if (image->columns == 1 || image->rows == 1)
        {
#if defined(IMAGEMAGICK_7)
            return ResizeImage(image, columns, rows, image->filter, exception);
#else
            return ResizeImage(image, columns, rows, image->filter, image->blur, exception);
#endif
        }
#if defined(IMAGEMAGICK_7) && defined(MAGICKCORE_HDRI_SUPPORT)
        if (!check_carvable_pixels(image, columns, rows, exception))
        {
            return NULL;
        }
#endif
    }
#endif

    return LiquidRescaleImage(image, columns, rows, delta_x, rigidity, exception);
}

DEFINE_GVL_STUB6(liquid_rescale_image, const Image *, const size_t, const size_t, const double, const double, ExceptionInfo *);


/**
 * Rescale image with seam carving.
 *
 * An image that has only one column or one row is resized like {#resize} does.
 *
 * With an HDRI version of ImageMagick 7, raises {Magick::ImageMagickError} if the pixel values are
 * too large for the Liquid Rescale Library. The limit is lower for a larger image.
 *
 * @overload liquid_rescale(columns, rows, delta_x = 0.0, rigidity = 0.0)
 *   @param columns [Numeric] The desired width. Must be between 1 and 2147483647. Should not
 *     exceed 200% of the original dimension.
 *   @param rows [Numeric] The desired height. Must be between 1 and 2147483647. Should not
 *     exceed 200% of the original dimension.
 *   @param delta_x [Numeric] Maximum seam transversal step (0 means straight seams). Must be
 *     between 0 and the longest side of the image and the result.
 *   @param rigidity [Numeric] Introduce a bias for non-straight seams (typically 0). Must fit
 *     in a single-precision float.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_liquid_rescale(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    unsigned long cols, rows;
    double delta_x = 0.0;
    double rigidity = 0.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 4:
            rigidity = NUM2DBL(argv[3]);
        case 3:
            delta_x = NUM2DBL(argv[2]);
        case 2:
            rows = NUM2ULONG(argv[1]);
            cols = NUM2ULONG(argv[0]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 4)", argc);
            break;
    }

    image = rm_check_readable(self);

    // ImageMagick passes the sides to liblqr as int.
    if (cols > INT_MAX || rows > INT_MAX)
    {
        rb_raise(rb_eArgError, "columns and rows must be between 1 and %d", INT_MAX);
    }

    // liblqr does not check these values and accesses memory out of bounds. A
    // delta_x above the longest side does not change the result. liblqr also
    // computes 2 * delta_x + 1 as an int.
    size_t max_delta_x = max(max(image->columns, image->rows), (size_t)max(cols, rows));
    max_delta_x = min(max_delta_x, (size_t)(INT_MAX / 2));
    if (!std::isfinite(delta_x) || delta_x < 0.0 || delta_x > (double)max_delta_x)
    {
        rb_raise(rb_eArgError, "delta_x must be between 0 and %" RMIuSIZE, max_delta_x);
    }
    if (!std::isfinite(rigidity) || std::fabs(rigidity) > FLT_MAX)
    {
        rb_raise(rb_eArgError, "rigidity must fit in a single-precision float");
    }

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, liquid_rescale_image, image, cols, rows, delta_x, rigidity, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Implement marshalling.
 *
 * @param str [String] the marshalled string
 * @return [Magic::Image] a new image
 * @see Image#_dump
 */
VALUE
Image__load(VALUE klass ATTRIBUTE_UNUSED, VALUE str)
{
    Image *image;
    ImageInfo *info;
    DumpedImage mi;
    ExceptionInfo *exception;
    char *blob;
    size_t length;

    str = rb_str_new_frozen(StringValue(str));
    blob = rm_str2cstr(&str, &length);

    // Must be at least as big as the 1st 4 fields in DumpedImage
    if (length <= (long)(sizeof(DumpedImage)-MaxTextExtent))
    {
        rb_raise(rb_eTypeError, "image is invalid or corrupted (too short)");
    }

    // Retrieve & validate the image format from the header portion
    mi.id = ((DumpedImage *)blob)->id;
    if (mi.id != DUMPED_IMAGE_ID)
    {
        rb_raise(rb_eTypeError, "image is invalid or corrupted (invalid header)");
    }

    mi.mj = ((DumpedImage *)blob)->mj;
    mi.mi = ((DumpedImage *)blob)->mi;
    if (   mi.mj != DUMPED_IMAGE_MAJOR_VERS
           || mi.mi > DUMPED_IMAGE_MINOR_VERS)
    {
        rb_raise(rb_eTypeError, "incompatible image format (can't be read)\n"
                 "\tformat version %d.%d required; %d.%d given",
                 DUMPED_IMAGE_MAJOR_VERS, DUMPED_IMAGE_MINOR_VERS,
                 mi.mj, mi.mi);
    }

    mi.len = ((DumpedImage *)blob)->len;

    // Must be bigger than the header
    if (length <= (mi.len + sizeof(DumpedImage) - MaxTextExtent))
    {
        rb_raise(rb_eTypeError, "image is invalid or corrupted (too short)");
    }

    info = CloneImageInfo(NULL);

    memcpy(info->magick, ((DumpedImage *)blob)->magick, mi.len);
    info->magick[mi.len] = '\0';

    exception = AcquireExceptionInfo();

    blob += offsetof(DumpedImage, magick) + mi.len;
    length -= offsetof(DumpedImage, magick) + mi.len;
    DECLARE_GVL_CALL(call, BlobToImage, info, blob, (size_t)length, exception);
    image = call.release(info).release(exception).run<Image *>();
    DestroyImageInfo(info);

    rm_check_exception(exception, image, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(str);

    image = rm_first_image(image);
    delete_fx_properties(image);

    return rm_image_new(image);
}


// aliases for common use of structure types; MagnifyImage, MinifyImage
typedef GVL_STRUCT_TYPE(MagnifyImage) GVL_STRUCT_TYPE(magnify);

/**
 * Scale an image proportionally to twice its size.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @param magnifier function to use for magnification
 * @return self if bang, otherwise a new image
 */
static VALUE
magnify(int bang, VALUE self, gvl_function_t fp)
{
    Image *image;
    Image *new_image;
    ExceptionInfo *exception;

    image = rm_image_get(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL_FP(call, magnify, fp, image, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}


/**
 * Scale an image proportionally to twice its size.
 *
 * @return [Magick::Image] a new image
 * @see Image#magnify!
 */
VALUE
Image_magnify(VALUE self)
{
    rm_check_readable(self);
    return magnify(False, self, GVL_FUNC(MagnifyImage));
}


/**
 * Scale an image proportionally to twice its size.
 * In-place form of {Image#magnify}.
 *
 * @return [Magick::Image] self
 * @see Image#magnify
 */
VALUE
Image_magnify_bang(VALUE self)
{
    rm_check_frozen(self);
    return magnify(True, self, GVL_FUNC(MagnifyImage));
}


/**
 * Support Marshal.dump.
 *
 * @return [Array<String>] The first element in the array is the file name. The second element is the string
 *   of blob.
 */
VALUE
Image_marshal_dump(VALUE self)
{
    Image *image;
    Info *info;
    unsigned char *blob;
    size_t length;
    VALUE ary;
    ExceptionInfo *exception;

    if (OBJ_FROZEN(self))
    {
        return write_copy(self, Image_marshal_dump);
    }

    image = rm_check_readable(self);

    info = CloneImageInfo(NULL);
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to initialize Info object");
    }

    ary = rb_ary_new2(2);
    rb_ary_store(ary, 0, rb_str_new2(image->filename));

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ImageToBlob, info, image, &length, exception);
    blob = call.update(self).release(info).release(exception).free_result().run<unsigned char *>();

    // Destroy info before raising an exception
    DestroyImageInfo(info);
    if (blob && exception->severity >= ErrorException)
    {
        magick_free((void*)blob);
        blob = NULL;
        length = 0;
    }
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);

    rb_ary_store(ary, 1, rb_str_new((char *)blob, (long)length));
    magick_free((void*)blob);

    return ary;
}


/**
 * Support Marshal.load.
 *
 * @param ary [Array<String>] the array returned from {Image#marshal_dump}
 * @return self
 */
VALUE
Image_marshal_load(VALUE self, VALUE ary)
{
    VALUE blob, filename;
    Info *info;
    Image *new_image;
    ExceptionInfo *exception;

    check_replaceable(self);
    Check_Type(ary, T_ARRAY);

    filename = rb_ary_entry(ary, 0);
    blob = rb_ary_entry(ary, 1);

    filename = StringValue(filename);
    blob = rb_str_new_frozen(StringValue(blob));

    info = CloneImageInfo(NULL);
    if (!info)
    {
        rb_raise(rb_eNoMemError, "not enough memory to initialize Info object");
    }

    exception = AcquireExceptionInfo();
    if (filename != Qnil)
    {
        strlcpy(info->filename, RSTRING_PTR(filename), sizeof(info->filename));
    }
    DECLARE_GVL_CALL(call, BlobToImage, info, RSTRING_PTR(blob), (size_t)RSTRING_LEN(blob), exception);
    new_image = call.update(self).release(info).release(exception).run<Image *>();

    // Destroy info before raising an exception
    DestroyImageInfo(info);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
    rm_ensure_result(new_image);

    new_image = rm_first_image(new_image);
    delete_fx_properties(new_image);
    replace_image(self, new_image);

    RB_GC_GUARD(filename);
    RB_GC_GUARD(blob);

    return self;
}

/**
 * Return the image's clip mask, or nil if it doesn't have a clip mask.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Distinguish from Image#clip_mask
 *
 * @param self the image
 * @return copy of the current clip-mask or nil
 */
static VALUE
get_image_mask(VALUE self)
{
    Image *image = rm_check_readable(self);
    Image *mask;
    ExceptionInfo *exception;

    exception = AcquireExceptionInfo();

    // The returned clip mask is a clone, ours to keep.
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, GetImageMask, image, WritePixelMask, exception);
    mask = call.read(self).release(exception).run<Image *>();
#else
    DECLARE_GVL_CALL(call, GetImageClipMask, image, exception);
    mask = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, mask, DestroyOnError);

    DestroyExceptionInfo(exception);

    return mask ? rm_image_new(mask) : Qnil;
}

/**
 * Associate a mask with the image.
 *
 * No Ruby usage (internal function)
 *
 * @param self the image
 * @param mask the mask
 * @return copy of the current clip-mask or nil
 * @see get_image_mask
 */
#if defined(IMAGEMAGICK_7)
static VALUE
set_image_mask(VALUE self, VALUE mask)
{
    Image *image;
    Image *mask_image, *resized_image;
    Image *clip_mask;
    ExceptionInfo *exception;

    if (mask != Qnil)
    {
        mask = rm_cur_image(mask);
        mask_image = rm_check_readable(mask);
    }
    image = rm_check_frozen(self);
    clip_mask = mask != Qnil ? rm_clone_image(mask_image, mask, self) : NULL;
    exception = AcquireExceptionInfo();

    if (mask != Qnil)
    {
        // The masks of the mask image would keep some of its pixels out of the
        // resize and of the steps below. The ImageMagick 6 path drops them too.
        static const ChannelType channels[] = { ReadMaskChannel, WriteMaskChannel, CompositeMaskChannel };
        static const PixelMask types[] = { ReadPixelMask, WritePixelMask, CompositePixelMask };
        for (int n = 0; n < 3; n++)
        {
            if (clip_mask->channels & channels[n])
            {
                DECLARE_GVL_CALL(unmask_call, SetImageMask, clip_mask, types[n], NULL, exception);
                unmask_call.update(self).read(mask).destroy(clip_mask).release(exception).run<void>();
                rm_check_exception(exception, clip_mask, DestroyOnError);
            }
        }

        // Resize if necessary
        if (clip_mask->columns != image->columns || clip_mask->rows != image->rows)
        {
            DECLARE_GVL_CALL(call, ResizeImage, clip_mask, image->columns, image->rows, image->filter, exception);
            resized_image = call.update(self).read(mask).destroy(clip_mask).release(exception).run<Image *>();
            DestroyImage(clip_mask);
            rm_check_exception(exception, resized_image, DestroyOnError);
            if (!resized_image)
            {
                DestroyExceptionInfo(exception);
                rm_ensure_result(resized_image);
            }
            clip_mask = resized_image;
        }

        // ImageMagick 6 builds the mask from the inverted alpha of a mask that
        // has one. SetImageMask reads the intensity, and the average intensity
        // of the separated gray is its value in any colorspace.
        if (clip_mask->alpha_trait & (UpdatePixelTrait | BlendPixelTrait))
        {
            Image *alpha_image;

            DECLARE_GVL_CALL(separate_call, SeparateImage, clip_mask, AlphaChannel, exception);
            alpha_image = separate_call.update(self).read(mask).destroy(clip_mask).release(exception).run<Image *>();
            DestroyImage(clip_mask);
            rm_check_exception(exception, alpha_image, DestroyOnError);
            if (!alpha_image)
            {
                DestroyExceptionInfo(exception);
                rm_ensure_result(alpha_image);
            }
            clip_mask = alpha_image;
            DECLARE_GVL_CALL(negate_call, NegateImage, clip_mask, MagickFalse, exception);
            negate_call.update(self).read(mask).destroy(clip_mask).release(exception).run<void>();
            rm_check_exception(exception, clip_mask, DestroyOnError);
            clip_mask->intensity = AveragePixelIntensityMethod;
        }
    }
    DestroyExceptionInfo(exception);
    set_pixel_mask(self, WritePixelMask, mask, clip_mask, clip_mask);

    // Always return a copy of the mask!
    return get_image_mask(self);
}
#else
static VALUE
set_image_mask(VALUE self, VALUE mask)
{
    Image *image;
    Image *mask_image, *resized_image;
    Image *clip_mask;
    long x, y;
    PixelPacket *q;
    ExceptionInfo *exception;

    if (mask != Qnil)
    {
        mask = rm_cur_image(mask);
        mask_image = rm_check_readable(mask);
    }
    image = rm_check_frozen(self);

    if (mask != Qnil)
    {
        clip_mask = rm_clone_image(mask_image, mask, self);

        // The clip mask and the mask of the mask image would keep some of its
        // pixels out of the resize and of the gray below.
        if (clip_mask->clip_mask)
        {
            DECLARE_GVL_CALL(unclip_call, SetImageClipMask, clip_mask, NULL);
            unclip_call.update(self).read(mask).destroy(clip_mask).run<void>();
        }
        if (clip_mask->mask)
        {
            DECLARE_GVL_CALL(unmask_call, SetImageMask, clip_mask, NULL);
            unmask_call.update(self).read(mask).destroy(clip_mask).run<void>();
        }

        // Resize if necessary
        if (clip_mask->columns != image->columns || clip_mask->rows != image->rows)
        {
            exception = AcquireExceptionInfo();
            DECLARE_GVL_CALL(call, ResizeImage, clip_mask, image->columns, image->rows, UndefinedFilter, 1.0, exception);
            resized_image = call.update(self).read(mask).destroy(clip_mask).release(exception).run<Image *>();
            DestroyImage(clip_mask);
            rm_check_exception(exception, resized_image, DestroyOnError);
            DestroyExceptionInfo(exception);
            rm_ensure_result(resized_image);
            clip_mask = resized_image;
        }

        // The following section is copied from mogrify.c (6.2.8-8)
        exception = AcquireExceptionInfo();

        for (y = 0; y < (long) clip_mask->rows; y++)
        {
            DECLARE_GVL_CALL(pixels_call, GetAuthenticPixels, clip_mask, 0, y, clip_mask->columns, 1, exception);
            q = pixels_call.read(self).keep_thread().destroy(clip_mask).release(exception).run<PixelPacket *>();
            rm_check_exception(exception, clip_mask, DestroyOnError);

            if (!q)
            {
                break;
            }
            for (x = 0; x < (long) clip_mask->columns; x++)
            {
                if (clip_mask->matte == MagickFalse)
                {
                    q->opacity = PIXEL_INTENSITY(q);
                }
#if defined(MAGICKCORE_HDRI_SUPPORT)
                // With HDRI, a resize can leave an opacity outside the range,
                // and the clip mask would keep a pixel whose value is negative.
                if (q->opacity < 0)
                {
                    q->opacity = 0;
                }
                else if (q->opacity > QuantumRange)
                {
                    q->opacity = QuantumRange;
                }
#endif
                q->red = q->opacity;
                q->green = q->opacity;
                q->blue = q->opacity;
                q += 1;
            }

            DECLARE_GVL_CALL(sync_call, SyncAuthenticPixels, clip_mask, exception);
            sync_call.read(self).keep_thread().destroy(clip_mask).release(exception).run<void>();
            rm_check_exception(exception, clip_mask, DestroyOnError);
        }
        DestroyExceptionInfo(exception);

        DECLARE_GVL_CALL(class_call, SetImageStorageClass, clip_mask, DirectClass);
        class_call.update(self).read(mask).destroy(clip_mask).run<void>();
        rm_check_image_exception(clip_mask, DestroyOnError);

        clip_mask->matte = MagickTrue;

        // SetImageClipMask clones the clip_mask image. We can
        // destroy our copy after SetImageClipMask is done with it.

        DECLARE_GVL_CALL(mask_call, SetImageClipMask, image, clip_mask);
        mask_call.update(self).destroy(clip_mask).run<void>();
        DestroyImage(clip_mask);
    }
    else
    {
        DECLARE_GVL_CALL(mask_call, SetImageClipMask, image, NULL);
        mask_call.update(self).run<void>();
    }

    RB_GC_GUARD(mask);

    // Always return a copy of the mask!
    return get_image_mask(self);
}
#endif


/**
 * Get/Sets an image clip mask created from the specified mask image.
 * The mask image must have the same dimensions as the image being masked.
 * If not, the mask image is resized to match. If the mask image has an alpha channel the opacity of
 * each pixel is used to define the mask. Otherwise, the intensity (gray level) of each pixel is
 * used.
 *
 * In general, if the mask image does not have an alpha channel, a white pixel in the mask prevents
 * changes to the corresponding pixel in the image being masked, while a black pixel allows changes.
 * A pixel that is neither black nor white will allow partial changes depending on its intensity.
 *
 * @overload mask()
 *   Get an image clip mask.
 *
 * @overload mask(image)
 *   Set an image clip mask.
 *   @param image [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *
 * @return [Magick::Image, nil] the mask image
 */
VALUE
Image_mask(int argc, VALUE *argv, VALUE self)
{
    VALUE mask;

    rm_check_readable(self);
    if (argc == 0)
    {
        return get_image_mask(self);
    }
    if (argc > 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (expected 0 or 1, got %d)", argc);
    }

    rm_check_frozen(self);
    mask = argv[0];
    return set_image_mask(self, mask);
}


/**
 * Return the matte color. The name is in sRGB, even for a CMYK image.
 *
 * @return [String] the matte color
 */
VALUE
Image_matte_color(VALUE self)
{
    Image *image = rm_check_readable(self);
    return rm_srgb_pixelcolor_to_color_name(image, &image->matte_color);
}

/**
 * Set the matte color.
 *
 * @param color [Magick::Pixel, String] the matte color
 * @return [Magick::Pixel, String] the given color
 */
VALUE
Image_matte_color_eq(VALUE self, VALUE color)
{
    Image *image = rm_check_frozen(self);
    PixelColor matte_color = image->matte_color;

    Color_to_PixelColor(&matte_color, color);
    image = rm_check_frozen(self);
    image->matte_color = matte_color;
    return color;
}


/**
 * Makes transparent all the pixels that are the same color as the pixel at x, y, and are neighbors.
 *
 * @overload Image#matte_flood_fill(color, x, y, method_obj, alpha:)
 *   @param color [Magick::Pixel, String] the color name
 *   @param x_obj [Numeric] x position
 *   @param y_obj [Numeric] y position
 *   @param method_obj [Magick::PaintMethod] which method to call: FloodfillMethod or FillToBorderMethod
 *   @param alpha [Numeric] the alpha
 *   @return [Magick::Image] a new image
 */
VALUE
Image_matte_flood_fill(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    Pixel target;
    Quantum alpha;
    long x, y;
    PaintMethod method;
    DrawInfo *draw_info;
    MagickPixel target_mpp;
    MagickBooleanType invert;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
    VALUE color_obj, x_obj, y_obj, method_obj, kwargs;

    image = rm_check_readable(self);

    rb_scan_args(argc, argv, "4:", &color_obj, &x_obj, &y_obj, &method_obj, &kwargs);

    alpha = get_named_alpha_value(kwargs);

    image = rm_check_readable(self);
    color_to_image_pixel(image->colorspace, &target, color_obj);
    VALUE_TO_ENUM(method_obj, method, PaintMethod);
    if (!(method == FloodfillMethod || method == FillToBorderMethod))
    {
        rb_raise(rb_eArgError, "paint method_obj must be FloodfillMethod or "
                 "FillToBorderMethod (%d given)", method);
    }
    x = NUM2LONG(x_obj);
    y = NUM2LONG(y_obj);
    image = rm_check_readable(self);
    if ((unsigned long)x > image->columns || (unsigned long)y > image->rows)
    {
        rb_raise(rb_eArgError, "target out of range. %ldx%ld given, image is %" RMIuSIZE "x%" RMIuSIZE "",
                 x, y, image->columns, image->rows);
    }

    if (method == FillToBorderMethod)
    {
        invert = MagickTrue;
        border_color_to_colorspace(image, &target, image->colorspace);
    }
    else
    {
        invert = MagickFalse;
    }

    new_image = rm_clone_image(image, self);

    // FloodfillPaintImage looks for the opacity in the DrawInfo.fill field.
    draw_info = CloneDrawInfo(NULL, NULL);
    if (!draw_info)
    {
        DestroyImage(new_image);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
#if defined(IMAGEMAGICK_7)
    rm_set_pixelinfo_alpha(&draw_info->fill, alpha);
#else
    draw_info->fill.opacity = QuantumRange - alpha;
#endif

    rm_init_magickpixel(new_image, &target_mpp);
    target_mpp.red   = (MagickRealType) target.red;
    target_mpp.green = (MagickRealType) target.green;
    target_mpp.blue  = (MagickRealType) target.blue;
#if defined(IMAGEMAGICK_7)
    rm_set_pixelinfo_alpha(&target_mpp, (MagickRealType) target.alpha);
    target_mpp.black = (MagickRealType) target.black;
#else
    target_mpp.opacity = (MagickRealType) target.opacity;
    target_mpp.index = (MagickRealType) target.black;
#endif

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, OpacityChannel);
    DECLARE_GVL_CALL(call, FloodfillPaintImage, new_image, draw_info, &target_mpp, x, y, invert, exception);
    call.read(self).destroy(new_image).release(draw_info).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    DestroyDrawInfo(draw_info);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, FloodfillPaintImage, new_image, OpacityChannel, draw_info, &target_mpp, x, y, invert);
    call.read(self).destroy(new_image).release(draw_info).run<void>();
    DestroyDrawInfo(draw_info);

    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Apply a digital filter that improves the quality of a noisy image. Each pixel is replaced by the
 * median in a set of neighboring pixels as defined by radius.
 *
 * @overload median_filter(radius = 0.0)
 *   @param radius [Numeric] The filter radius.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_median_filter(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double radius = 0.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, StatisticImage, image, MedianStatistic, (size_t)radius, (size_t)radius, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Get the mean error per pixel computed when a image is color reduced.
 *
 * @return [Float] the mean error per pixel
 */
VALUE
Image_mean_error_per_pixel(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READERF(mean_error_per_pixel, error.mean_error_per_pixel, dbl);
}


/**
 * Return the officially registered (or de facto) MIME media-type corresponding to the image format.
 *
 * @return [String, nil] the mime type
 */
VALUE
Image_mime_type(VALUE self)
{
    Image *image;
    char *type;
    VALUE mime_type;

    image = rm_check_readable(self);
    type = MagickToMime(image->magick);
    if (!type)
    {
        return Qnil;
    }
    mime_type = rb_str_new2(type);

    // The returned string must be deallocated by the user.
    magick_free(type);

    RB_GC_GUARD(mime_type);

    return mime_type;
}


/**
 * Scale an image proportionally to half its size.
 *
 * @return [Magick::Image] a new image
 * @see Image#minify!
 */
VALUE
Image_minify(VALUE self)
{
    rm_check_readable(self);
    return magnify(False, self, GVL_FUNC(MinifyImage));
}


/**
 * Scale an image proportionally to half its size.  In-place form of {Image#minify}.
 *
 * @return [Magick::Image] self
 * @see Image#minify
 */
VALUE
Image_minify_bang(VALUE self)
{
    rm_check_frozen(self);
    return magnify(True, self, GVL_FUNC(MinifyImage));
}


/**
 * Changes the brightness, saturation, and hue.
 *
 * @overload modulate(brightness = 1.0, saturation = 1.0, hue = 1.0)
 *   @param brightness [Numeric, String] The percent change in the brightness.
 *     Must be a positive number or a string in the form "NN%".
 *   @param saturation [Numeric, String] The percent change in the saturation.
 *     Must be a number or a string in the form "NN%".
 *   @param hue [Numeric, String] The percent change in the hue.
 *     Must be a number or a string in the form "NN%".
 *   @return [Magick::Image] a new image
 */
VALUE
Image_modulate(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double pct_brightness = 100.0,
    pct_saturation = 100.0,
    pct_hue        = 100.0;
    char modulate[100];
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 3:
            pct_hue        = rm_percentage2(argv[2], 1.0, false) * 100.0;
        case 2:
            pct_saturation = rm_percentage2(argv[1], 1.0, false) * 100.0;
        case 1:
            pct_brightness = rm_percentage(argv[0], 1.0) * 100.0;
            break;
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 3)", argc);
            break;
    }

    if (pct_brightness <= 0.0)
    {
        rb_raise(rb_eArgError, "brightness is %g%%, must be positive", pct_brightness);
    }
    snprintf(modulate, sizeof(modulate), "%f%%,%f%%,%f%%", pct_brightness, pct_saturation, pct_hue);

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ModulateImage, new_image, modulate, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, ModulateImage, new_image, modulate);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Return true if the image type is BilevelType, for example after reading a PBM file or setting
 * image_type to BilevelType. The pixels are not examined.
 *
 * @return [Boolean] true if monochrome, false otherwise
 */
VALUE
Image_monochrome_q(VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return has_image_attribute(self, IsImageMonochrome);
#else
    return has_attribute(self, IsMonochromeImage);
#endif
}


/**
 * Tile size and offset within an image montage. Only valid for montage images.
 *
 * @return [String, nil] the tile size and offset
 */
VALUE
Image_montage(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(montage, str);
}


#if !defined(IMAGEMAGICK_7)
/**
 * Check whether MotionBlurImage and RotationalBlurImageChannel can blur the image. They read the
 * black channel of a CMYK image without checking that it exists. A pinged TIFF image has none.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param exception the exception
 * @return true if the image can be blurred
 */
static bool
can_blur(const Image *image, ExceptionInfo *exception)
{
    if (image->colorspace != CMYKColorspace)
    {
        return true;
    }

    CacheView *view = AcquireVirtualCacheView(image, exception);
    bool has_black = GetCacheViewVirtualPixels(view, 0, 0, 1, 1, exception) && GetCacheViewVirtualIndexQueue(view);
    DestroyCacheView(view);
    return has_black;
}


static Image *
motion_blur_image(const Image *image, const double radius, const double sigma, const double angle, ExceptionInfo *exception)
{
    return can_blur(image, exception) ? MotionBlurImage(image, radius, sigma, angle, exception) : NULL;
}

DEFINE_GVL_STUB5(motion_blur_image, const Image *, const double, const double, const double, ExceptionInfo *);


static Image *
radial_blur_image(const Image *image, const ChannelType channels, const double angle, ExceptionInfo *exception)
{
    return can_blur(image, exception) ? RotationalBlurImageChannel(image, channels, angle, exception) : NULL;
}

DEFINE_GVL_STUB4(radial_blur_image, const Image *, const ChannelType, const double, ExceptionInfo *);
#endif


// aliases for common use of structure types; MotionBlurImage, motion_blur_image, SketchImage
typedef GVL_STRUCT_TYPE(SketchImage) GVL_STRUCT_TYPE(motion_blur);

/**
 * Called from Image_motion_blur and Image_sketch.
 *
 * No Ruby usage (internal function)
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param fp the blur function to call
 * @return a new image
 * @see Image_motion_blur
 * @see Image_sketch
 */
static VALUE
motion_blur(int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    double radius = 0.0;
    double sigma = 1.0;
    double angle = 0.0;
    ExceptionInfo *exception;

    switch (argc)
    {
        case 3:
            angle = NUM2DBL(argv[2]);
        case 2:
            sigma = NUM2DBL(argv[1]);
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 3)", argc);
            break;
    }

    check_sigma(sigma);

    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL_FP(call, motion_blur, fp, image, radius, sigma, angle, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Simulate motion blur. Convolve the image with a Gaussian operator of the given radius and
 * standard deviation (sigma). For reasonable results, radius should be larger than sigma. Use a
 * radius of 0 and motion_blur selects a suitable radius for you. Angle gives the angle of the
 * blurring motion.
 *
 * @overload motion_blur(radius = 0.0, sigma = 1.0, angle = 0.0)
 *   @param radius [Numeric] The radius
 *   @param sigma [Numeric] The standard deviation. This value cannot be 0.0.
 *   @param angle [Numeric] The angle (in degrees)
 *   @return [Magick::Image] a new image
 */
VALUE
Image_motion_blur(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
#if defined(IMAGEMAGICK_7)
    return motion_blur(argc, argv, self, GVL_FUNC(MotionBlurImage));
#else
    return motion_blur(argc, argv, self, GVL_FUNC(motion_blur_image));
#endif
}


/**
 * Negate the colors in the reference image. The grayscale option means that only grayscale values
 * within the image are negated.
 *
 * @overload negate(grayscale = false)
 *   @param grayscale [Boolean] If the grayscale argument is true, only the grayscale values are negated.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_negate(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickBooleanType grayscale = MagickFalse;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    if (argc == 1)
    {
        grayscale = (MagickBooleanType)RTEST(argv[0]);
    }
    else if (argc > 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
    }

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, NegateImage, new_image, grayscale, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, NegateImage, new_image, grayscale);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Negate the colors on a particular channel. The grayscale option means that
 * only grayscale values within the image are negated.
 *
 * @overload negate_channel(grayscale = false, channel = Magick::AllChannels)
 *   @param grayscale [Boolean] If the grayscale argument is true, only the grayscale values are
 *     negated.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload negate_channel(grayscale = false, *channels)
 *   @param grayscale [Boolean] If the grayscale argument is true, only the grayscale values are
 *     negated.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_negate_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    MagickBooleanType grayscale = MagickFalse;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There can be at most 1 remaining argument.
    if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }
    else if (argc == 1)
    {
        grayscale = (MagickBooleanType)RTEST(argv[0]);
    }

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, NegateImage, new_image, grayscale, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, NegateImageChannel, new_image, channels, grayscale);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * "Allocate" a new Image object
 *
 * @return [Magick::Image] a newly allocated image
 */
VALUE
Image_alloc(VALUE klass)
{
    MagickImage *magick_image;

    return TypedData_Make_Struct(klass, MagickImage, &rm_image_data_type, magick_image);
}

#if defined(IMAGEMAGICK_6)
/**
 * Raise the error that ImageMagick left on a new image. An image with no
 * columns or rows is allowed as before, so its error is cleared instead.
 *
 * No Ruby usage (internal function)
 *
 * @param image the new image
 * @param cols the requested width
 * @param rows the requested height
 */
static void
check_new_image_exception(Image *image, unsigned long cols, unsigned long rows)
{
    if (cols == 0 || rows == 0)
    {
        ClearMagickException(&image->exception);
        return;
    }
    rm_check_image_exception(image, RetainOnError);
}
#endif

/**
 * Initialize a new Image object If the fill argument is omitted, fill with background color.
 *
 * @overload initialize(cols, rows, fill = nil)
 *   @param cols [Numeric] the image width
 *   @param rows [Numeric] the image height
 *   @param fill [Magick::HatchFill, Magick::SolidFill] if object is given as fill argument,
 *     background color will be filled using it.
 *   @return [Magick::Image] self
 */
VALUE
Image_initialize(int argc, VALUE *argv, VALUE self)
{
    VALUE fill = Qnil;
    Info *info;
    VALUE info_obj;
    Image *image;
    unsigned long cols, rows;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    switch (argc)
    {
        case 3:
            fill = argv[2];
        case 2:
            rows = NUM2ULONG(argv[1]);
            cols = NUM2ULONG(argv[0]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 3)", argc);
            break;
    }

    // Create a new Info object to use when creating this image.
    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    image = rm_acquire_image(info);
    if (!image)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

    rm_set_option_artifacts(image, info);

    // NOW store a real image in the image object.
    replace_image(self, image);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SetImageExtent, image, cols, rows, exception);
    call.update(self).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SetImageExtent, image, cols, rows);
    call.update(self).run<void>();
    check_new_image_exception(image, cols, rows);
#endif

    // The memory of the pixels is not initialized, and the fill may leave some of
    // them as they are. Make them black before the colorspace changes.
    if (!NIL_P(fill))
    {
#if defined(IMAGEMAGICK_7)
        exception = AcquireExceptionInfo();
        DECLARE_GVL_CALL(call, ResetImagePixels, image, exception);
        call.update(self).release(exception).run<void>();
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
#elif defined(IMAGEMAGICK_GREATER_THAN_EQUAL_6_9_10)
        DECLARE_GVL_CALL(call, ResetImagePixels, image, &image->exception);
        call.update(self).run<void>();
        check_new_image_exception(image, cols, rows);
#else
        PixelPacket background_color = image->background_color;

        image->background_color = PixelPacket();
        DECLARE_GVL_CALL(call, SetImageBackgroundColor, image);
        call.update(self).run<void>();
        image->background_color = background_color;
        check_new_image_exception(image, cols, rows);
#endif
    }

    rm_sync_image_options(image, info, self);

    // If the caller did not supply a fill argument, call SetImageBackgroundColor
    // to fill the image using the background color. The background color can
    // be set by specifying it when creating the Info parm block.
    if (NIL_P(fill))
    {
#if defined(IMAGEMAGICK_7)
        exception = AcquireExceptionInfo();
        DECLARE_GVL_CALL(call, SetImageBackgroundColor, image, exception);
        call.update(self).release(exception).run<void>();
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);
#else
        DECLARE_GVL_CALL(call, SetImageBackgroundColor, image);
        call.update(self).run<void>();
        check_new_image_exception(image, cols, rows);
#endif
    }
    // fillobj.fill(self)
    else
    {
        rb_funcall(fill, rm_ID_fill, 1, self);
    }

    RB_GC_GUARD(fill);
    RB_GC_GUARD(info_obj);

    return self;
}


// Give the image a pixel cache that no other image shares, so that two Image
// objects never use one at once. ImageMagick copies the pixels only when the
// cache is shared, which is rare here since rm_copy_image makes the copies
// that Ruby keeps.
static void
own_pixel_cache(Image *image)
{
    ExceptionInfo *exception;

    // Image#initialize sets an image before it has a size, and opening a cache
    // for it would fail.
    if (image->columns == 0 || image->rows == 0)
    {
        return;
    }
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    if (!SetImageStorageClass(image, image->storage_class, exception))
    {
        rm_raise_exception(exception);
    }
#else
    if (!SetImageStorageClass(image, image->storage_class))
    {
        InheritException(exception, &image->exception);
        ClearMagickException(&image->exception);
        rm_raise_exception(exception);
    }
#endif
    DestroyExceptionInfo(exception);
}


/**
 * Copy an image with a pixel cache of its own, for Ruby to keep.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param owner the Image object that holds image, an Array of the Image objects
 *   whose images are linked with it, or nil
 * @param held another object that the caller uses after the copy, such as an
 *   Image or the Montage options, an Array of them, or nil
 * @param changes whether the caller changes the images of owner after the copy
 * @return the copy
 */
Image *
rm_copy_image(Image *image, VALUE owner, VALUE held, bool changes)
{
    Image *copy;
    ExceptionInfo *exception;
    MagickBooleanType okay;

    copy = rm_clone_image(image, owner, held, changes);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, SetImageStorageClass, copy, copy->storage_class, exception);
#else
    // CloneImage passes on what is left in the exception of the image.
    ClearMagickException(&copy->exception);
    DECLARE_GVL_CALL(call, SetImageStorageClass, copy, copy->storage_class);
#endif
    okay = call.hold(owner, changes).hold(held).keep_thread().destroy(copy).release(exception).run<MagickBooleanType>();
    if (!okay)
    {
#if defined(IMAGEMAGICK_6)
        InheritException(exception, &copy->exception);
#endif
        DestroyImage(copy);
        rm_raise_exception(exception);
    }
    DestroyExceptionInfo(exception);

    return copy;
}


/**
 * Create a new Image object from an Image structure.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Since the Image is already created we don't need to call
 *     Image_initialize.
 *
 * @param image the Image structure
 * @return a new image
 */
VALUE
rm_image_new(Image *image)
{
    VALUE image_obj;

    rm_ensure_result(image);

    image_obj = Image_alloc(Class_Image);
    rm_image_set(image_obj, image);
    return image_obj;
}


/**
 * Get the ImageMagick image of an Image object.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the Image object
 * @return the image, or NULL if it has been destroyed
 */
Image *
rm_image_get(VALUE obj)
{
    MagickImage *magick_image;

    TypedData_Get_Struct(obj, MagickImage, &rm_image_data_type, magick_image);
    return magick_image->image;
}


/**
 * Store an ImageMagick image in an Image object.
 *
 * No Ruby usage (internal function)
 *
 * @param obj the Image object
 * @param image the image, or NULL to leave the object destroyed
 */
void
rm_image_set(VALUE obj, Image *image)
{
    MagickImage *magick_image;

    TypedData_Get_Struct(obj, MagickImage, &rm_image_data_type, magick_image);
    magick_image->image = image;
    if (image)
    {
        own_pixel_cache(image);
    }
}


/**
 * Wrap an image without checking that it has a pixel cache of its own: an
 * image that ImageMagick has just read, or a copy that shares the cache only
 * with an image that a call marks, for as long as the call runs.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return a new Image object
 */
VALUE
rm_image_wrap(Image *image)
{
    VALUE image_obj;
    MagickImage *magick_image;

    rm_ensure_result(image);

    image_obj = Image_alloc(Class_Image);
    TypedData_Get_Struct(image_obj, MagickImage, &rm_image_data_type, magick_image);
    magick_image->image = image;
    return image_obj;
}


/**
 * Enhance the contrast of a color image by adjusting the pixels color to span the entire range of
 * colors available.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_normalize(VALUE self)
{
    Image *image, *new_image;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, NormalizeImage, new_image, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, NormalizeImage, new_image);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Enhances the contrast of a color image by adjusting the pixel color to span the entire range of
 * colors available. Only the specified channels are normalized.
 *
 * @overload normalize_channel(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload normalize_channel(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_normalize_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    // Ensure all arguments consumed.
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, NormalizeImage, new_image, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, NormalizeImageChannel, new_image, channels);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Get the normalized mean error per pixel computed when an image is color reduced.
 *
 * @return [Float] the normalized mean error
 */
VALUE
Image_normalized_mean_error(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READERF(normalized_mean_error, error.normalized_mean_error, dbl);
}

/**
 * Get The normalized maximum error per pixel computed when an image is color reduced.
 *
 * @return [Float] the normalized maximum error
 */
VALUE
Image_normalized_maximum_error(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READERF(normalized_maximum_error, error.normalized_maximum_error, dbl);
}


/**
 * Return the number of unique colors in the image.
 *
 * @return [Integer] number of unique colors
 */
VALUE
Image_number_colors(VALUE self)
{
    Image *image;
    ExceptionInfo *exception;
    size_t n = 0;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, GetNumberColors, image, NULL, exception);
    n = call.read(self).release(exception).run<size_t>();
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    return ULONG2NUM(n);
}


/**
 * Get the number of bytes to skip over when reading raw image.
 *
 * @return [Integer] the offset
 */
VALUE
Image_offset(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(offset, long);
}

/**
 * Set the number of bytes to skip over when reading raw image.
 *
 * @param val [Numeric] the offset
 * @return [Numeric] the given offset
 */
VALUE
Image_offset_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(offset, long);
}


/**
 * Apply a special effect filter that simulates an oil painting.
 *
 * @overload oil_paint(radius = 3.0)
 *   @param radius [Numeric] The radius of the Gaussian in pixels.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_oil_paint(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double radius = 3.0;
    ExceptionInfo *exception;
#if defined(IMAGEMAGICK_7)
    double sigma = 1.0;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, OilPaintImage, image, radius, sigma, exception);
#else
    DECLARE_GVL_CALL(call, OilPaintImage, image, radius, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Change any pixel that matches target with the color defined by fill.
 *
 *  - By default a pixel must match the specified target color exactly.
 *  - Use {Image#fuzz=} to set the amount of tolerance acceptable to consider two colors as the
 *    same.
 *
 * @param target [Magick::Pixel, String] the color name
 * @param fill [Magick::Pixel, String] the color for filling
 * @return [Magick::Image] a new image
 * @see Image#fuzz=
 */
VALUE
Image_opaque(VALUE self, VALUE target, VALUE fill)
{
    Image *image, *new_image;
    MagickPixel target_pp;
    MagickPixel fill_pp;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    // Allow color name or Pixel
    color_to_magickpixel(self, &target_pp, target);
    image = color_to_magickpixel(self, &fill_pp, fill);

    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, OpaquePaintImage, new_image, &target_pp, &fill_pp, MagickFalse, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, OpaquePaintImageChannel, new_image, DefaultChannels, &target_pp, &fill_pp, MagickFalse);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    if (!okay)
    {
        // Force exception
        DestroyImage(new_image);
        rm_ensure_result(NULL);
    }

    return rm_image_new(new_image);
}


/**
 * Changes all pixels having the target color to the fill color.
 * If invert is true, changes all the pixels that are not the target color to the fill color.
 *
 * @overload opaque_channel(target, fill, invert = false, fuzz = self.fuzz, channel = Magick::AllChannels)
 *   @param target [Magick::Pixel, String] the color name
 *   @param fill [Magick::Pixel, String] the color for filling
 *   @param invert [Boolean] If true, the target pixels are all the pixels that are not the target
 *     color.
 *   @param fuzz [Numeric] Colors within this distance are considered equal to the target color.
 *     The default is the value of the image's fuzz attribute. A given value is used instead of it.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload opaque_channel(target, fill, invert, fuzz, *channels)
 *   @param target [Magick::Pixel, String] the color name
 *   @param fill [Magick::Pixel, String] the color for filling
 *   @param invert [Boolean] If true, the target pixels are all the pixels that are not the target
 *     color.
 *   @param fuzz [Numeric] Colors within this distance are considered equal to the target color.
 *     The default is the value of the image's fuzz attribute. A given value is used instead of it.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_opaque_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickPixel target_pp, fill_pp;
    ChannelType channels;
    double keep, fuzz;
    MagickBooleanType okay, invert = MagickFalse;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 4)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    fuzz = 0.0;

    switch (argc)
    {
        case 4:
            fuzz = NUM2DBL(argv[3]);
            if (fuzz < 0.0)
            {
                rb_raise(rb_eArgError, "fuzz must be >= 0.0 (%g given)", fuzz);
            }
        case 3:
            invert = (MagickBooleanType)RTEST(argv[2]);
        case 2:
            // Allow color name or Pixel
            color_to_magickpixel(self, &fill_pp, argv[1]);
            image = color_to_magickpixel(self, &target_pp, argv[0]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (got %d, expected 2 or more)", argc);
            break;
    }

    // Default fuzz value is image's fuzz attribute. Read it only now, since
    // converting the arguments can replace the image.
    if (argc < 4)
    {
        fuzz = image->fuzz;
    }
    // ImageMagick uses the larger of the target's fuzz and the image's fuzz,
    // so the target must carry the given fuzz too.
    target_pp.fuzz = fuzz;

    new_image = rm_clone_image(image, self);
    keep = new_image->fuzz;
    new_image->fuzz = fuzz;

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, OpaquePaintImage, new_image, &target_pp, &fill_pp, invert, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    END_CHANNEL_MASK(new_image);
    new_image->fuzz = keep;
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, OpaquePaintImageChannel, new_image, channels, &target_pp, &fill_pp, invert);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();

    new_image->fuzz = keep;
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    if (!okay)
    {
        // Force exception
        DestroyImage(new_image);
        rm_ensure_result(NULL);
    }

    return rm_image_new(new_image);
}


/**
 * Returns true if all of the pixels in the receiver have an alpha value of OpaqueAlpha.
 *
 * @return [Boolean] true if opaque, false otherwise
 */
VALUE
Image_opaque_q(VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return has_attribute(self, IsImageOpaque);
#else
    return has_attribute(self, IsOpaqueImage);
#endif
}


// With HDRI, the ordered dither of ImageMagick 6 and 7 can leave values at
// twice QuantumRange, so the result is clamped as without HDRI. This clamps a
// channel that the map skips too, which matters only if it is out of range.
#if defined(IMAGEMAGICK_7)
static void
ordered_dither_image(VALUE self, Image *new_image, const char *threshold_map, ExceptionInfo *exception)
{
    DECLARE_GVL_CALL(call, OrderedDitherImage, new_image, threshold_map, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
#if defined(MAGICKCORE_HDRI_SUPPORT)
    if (exception->severity < ErrorException)
    {
        DECLARE_GVL_CALL(clamp_call, ClampImage, new_image, exception);
        clamp_call.read(self).destroy(new_image).release(exception).run<void>();
    }
#endif
}
#elif defined(MAGICKCORE_HDRI_SUPPORT)
static void
clamp_dithered_image(VALUE self, Image *new_image, ChannelType channels, ExceptionInfo *exception)
{
    if (exception->severity < ErrorException)
    {
        DECLARE_GVL_CALL(call, ClampImageChannel, new_image, channels);
        MagickBooleanType okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
        if (!okay)
        {
            InheritException(exception, &new_image->exception);
        }
    }
}
#endif


/**
 * Dithers the image to a predefined pattern. The threshold_map argument defines the pattern to use.
 *
 * - Default threshold_map is '2x2'
 * - Order of threshold_map must be 2, 3, or 4.
 *
 * @overload ordered_dither(threshold_map = '2x2')
 *   @param threshold_map [String, Numeric] the threshold
 *   @return [Magick::Image] a new image
 */
VALUE
Image_ordered_dither(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    int order;
    const char *threshold_map = "2x2";
    VALUE threshold_map_arg = Qnil;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    if (argc > 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
    }
    if (argc == 1)
    {
        if (TYPE(argv[0]) == T_STRING)
        {
            threshold_map_arg = rb_str_new_frozen(argv[0]);
            threshold_map = StringValueCStr(threshold_map_arg);
        }
        else
        {
            order = NUM2INT(argv[0]);
            if (order == 3)
            {
                threshold_map = "3x3";
            }
            else if (order == 4)
            {
                threshold_map = "4x4";
            }
            else if (order != 2)
            {
                rb_raise(rb_eArgError, "order must be 2, 3, or 4 (%d given)", order);
            }
        }
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    ordered_dither_image(self, new_image, threshold_map, exception);
#else
    DECLARE_GVL_CALL(call, OrderedPosterizeImage, new_image, threshold_map, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
#if defined(MAGICKCORE_HDRI_SUPPORT)
    clamp_dithered_image(self, new_image, DefaultChannels, exception);
#endif
#endif
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(threshold_map_arg);

    return rm_image_new(new_image);
}


/**
 * Get the value of the Exif Orientation Tag.
 *
 * @return [Magick::OrientationType] the orientation
 */
VALUE
Image_orientation(VALUE self)
{
    Image *image = rm_check_readable(self);
    return OrientationType_find(image->orientation);
}


/**
 * Set the orientation attribute.
 *
 * @param orientation [Magick::OrientationType] the orientation
 * @return [Magick::OrientationType] the given value
 */
VALUE
Image_orientation_eq(VALUE self, VALUE orientation)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(orientation, image->orientation, OrientationType);
    return orientation;
}


/**
 * The page attribute getter.
 *
 * @return [Magick::Rectangle] the page rectangle
 */
VALUE
Image_page(VALUE self)
{
    Image *image = rm_check_readable(self);
    return Import_RectangleInfo(&image->page);
}


/**
 * The page attribute setter.
 *
 * @param rect [Magick::Rectangle] the page rectangle
 * @return [Magick::Rectangle] the given value
 */
VALUE
Image_page_eq(VALUE self, VALUE rect)
{
    Image *image = rm_check_frozen(self);
    RectangleInfo page = image->page;

    Export_RectangleInfo(&page, rect);
    image = rm_check_frozen(self);
    image->page = page;
    return rect;
}


/**
 * Changes the opacity value of all the pixels that match color to the value specified by opacity.
 * If invert is true, changes the pixels that don't match color.
 *
 * @overload paint_transparent(color, invert, fuzz, alpha: Magick::TransparentAlpha)
 *   @param color [Magick::Pixel, String] the color name
 *   @param invert [Boolean] If true, the target pixels are all the pixels that are not the target
 *     color.
 *   @param fuzz [Numeric] Colors within this distance are considered equal to the target color.
 *     The default is the value of the image's fuzz attribute. A given value is used instead of it.
 *   @param alpha [Numeric] The new alpha value, either an alpha value or a number between 0 and
 *     QuantumRange. The default is TransparentAlpha.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_paint_transparent(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickPixel color;
    Quantum alpha = TransparentAlpha;
    double keep, fuzz;
    MagickBooleanType okay, invert;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
    VALUE color_obj, invert_obj, fuzz_obj, kwargs;

    image = rm_check_readable(self);

    rb_scan_args(argc, argv, "12:", &color_obj, &invert_obj, &fuzz_obj, &kwargs);

    image = color_to_magickpixel(self, &color, color_obj);
    invert = (invert_obj != Qnil) ? (MagickBooleanType)RTEST(invert_obj) : MagickFalse;
    fuzz = 0.0;
    if (fuzz_obj != Qnil)
    {
        fuzz = NUM2DBL(fuzz_obj);
        if (fuzz < 0.0)
        {
            rb_raise(rb_eArgError, "fuzz must be >= 0.0 (%g given)", fuzz);
        }
    }
    if (RTEST(kwargs))
    {
        alpha = get_named_alpha_value(kwargs);
    }

    image = rm_check_readable(self);
    // Default fuzz value is image's fuzz attribute. Read it only now, since
    // converting the arguments can replace the image.
    if (fuzz_obj == Qnil)
    {
        fuzz = image->fuzz;
    }
    // ImageMagick uses the larger of the target's fuzz and the image's fuzz,
    // so the target must carry the given fuzz too.
    color.fuzz = fuzz;
    new_image = rm_clone_image(image, self);

    // Use fuzz value from caller
    keep = new_image->fuzz;
    new_image->fuzz = fuzz;

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, TransparentPaintImage, new_image, (const MagickPixel *)&color, alpha, invert, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    new_image->fuzz = keep;
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, TransparentPaintImage, new_image, (const MagickPixel *)&color, (Quantum)(QuantumRange - alpha), invert);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();
    new_image->fuzz = keep;

    // Is it possible for TransparentPaintImage to silently fail?
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    if (!okay)
    {
        // Force exception
        DestroyImage(new_image);
        rm_ensure_result(NULL);
    }

    return rm_image_new(new_image);
}


/**
 * Return true if the image is PseudoClass and has 256 unique colors or less.
 *
 * @return [Boolean] true if palette, otherwise false
 */
VALUE
Image_palette_q(VALUE self)
{
#if defined(IMAGEMAGICK_7)
    return has_image_attribute(self, IsPaletteImage);
#else
    return has_attribute(self, IsPaletteImage);
#endif
}


/**
 * Returns all the properties of an image or image sequence except for the pixels.
 *
 * The colors of the colormap of a TGA or XWD file are not read. They are placeholder grays.
 *
 * @param file_arg [File, String] the file containing image data or file name
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [Array<Magick::Image>] an array of 1 or more new image objects (without pixel data)
 * @see Image#read
 */
VALUE
Image_ping(VALUE klass, VALUE file_arg)
{
    return rd_image(klass, file_arg, GVL_FUNC(PingImage));
}


/**
 * Get/set the color of the pixel at x, y.
 *
 * @overload pixel_color(x, y)
 *   Get the color
 *   @param x [Numeric] The x-coordinates of the pixel.
 *   @param y [Numeric] The y-coordinates of the pixel.
 *   @return [Magick::Pixel] the pixel at x, y.
 *
 * @overload pixel_color(x, y, color)
 *   Set the color
 *   @param x [Numeric] The x-coordinates of the pixel.
 *   @param y [Numeric] The y-coordinates of the pixel.
 *   @param color [Magick::Pixel, String] the color. A color name is converted to CMYK for a CMYK image.
 *   @return [Magick::Pixel] the old color at x, y.
 */
VALUE
Image_pixel_color(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    Pixel new_color;
#if defined(IMAGEMAGICK_7)
    PixelColor old_color;
#else
    PixelPacket old_color;
#endif
    ExceptionInfo *exception;
    long x, y;
    unsigned int set = False;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    Quantum *pixel;
    const Quantum *old_pixel;
#else
    PixelPacket *pixel;
    const PixelPacket *old_pixel;
    IndexPacket *indexes;
    IndexPacket old_black = 0;
    bool has_black;
#endif

    memset(&old_color, 0, sizeof(old_color));

    image = rm_check_readable(self);

    switch (argc)
    {
        case 3:
            rm_check_frozen(self);
            set = True;
        case 2:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 3)", argc);
            break;
    }

    x = NUM2LONG(argv[0]);
    y = NUM2LONG(argv[1]);
    image = set ? rm_check_frozen(self) : rm_check_readable(self);

    if (set)
    {
        // Replace with new color? The arg can be either a color name or
        // a Magick::Pixel.
        color_to_image_pixel(image->colorspace, &new_color, argv[2]);
        image = rm_check_frozen(self);
    }

    // Get the color of a pixel
    if (!set)
    {
        exception = AcquireExceptionInfo();
        CacheView *view = AcquireVirtualCacheView(image, exception);
        DECLARE_GVL_CALL(call, GetCacheViewVirtualPixels, view, x, y, 1, 1, exception);
        old_pixel = call.cleanup(destroy_cache_view, view).release(exception).keep_thread().run<decltype(old_pixel)>();
        check_cache_view_exception(view, exception);

        DestroyExceptionInfo(exception);

        // ImageMagick returns no pixel when the pixel offset overflows, so only the
        // background color is left to return, as GetOneVirtualPixel does.
        if (!old_pixel)
        {
            DestroyCacheView(view);
            return Pixel_from_PixelColor(&image->background_color);
        }

#if defined(IMAGEMAGICK_7)
        get_pixel_color(image, old_pixel, &old_color);
        DestroyCacheView(view);
        return Pixel_from_PixelColor(&old_color);
#else
        old_color = *old_pixel;
        indexes = const_cast<IndexPacket *>(GetCacheViewVirtualIndexQueue(view));
        // Some readers, such as that of TGA, keep an index that the colormap does
        // not have. Use the color of the pixel then.
        if (image->storage_class == PseudoClass && image->colormap && indexes && *indexes >= 0 && *indexes < image->colors)
        {
            old_color = image->colormap[(unsigned long)*indexes];
        }
        if (!image->matte)
        {
            old_color.opacity = OpaqueOpacity;
        }

        old_black = indexes && index_is_black(image) ? GetPixelIndex(indexes) : 0;
        DestroyCacheView(view);
        return pixel_from_packet(&old_color, old_black);
#endif
    }

    // ImageMagick segfaults if the pixel location is out of bounds.
    // Do what IM does and return the background color.
    if (x < 0 || y < 0 || (unsigned long)x >= image->columns || (unsigned long)y >= image->rows)
    {
        return Pixel_from_PixelColor(&image->background_color);
    }

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
#endif

#if defined(IMAGEMAGICK_6)
    has_black = index_is_black(image);
#endif
    if (image->storage_class == PseudoClass)
    {
#if defined(IMAGEMAGICK_7)
        DECLARE_GVL_CALL(call, SetImageStorageClass, image, DirectClass, exception);
        okay = call.update(self).release(exception).run<MagickBooleanType>();
        CHECK_EXCEPTION();
        if (!okay)
        {
            DestroyExceptionInfo(exception);
            rb_raise(Class_ImageMagickError, "SetImageStorageClass failed. Can't set pixel color.");
        }
#else
        DECLARE_GVL_CALL(call, SetImageStorageClass, image, DirectClass);
        okay = call.update(self).run<MagickBooleanType>();
        rm_check_image_exception(image, RetainOnError);
        if (!okay)
        {
            rb_raise(Class_ImageMagickError, "SetImageStorageClass failed. Can't set pixel color.");
        }
#endif
    }

#if defined(IMAGEMAGICK_6)
    exception = AcquireExceptionInfo();
#endif

    CacheView *view = AcquireAuthenticCacheView(image, exception);
    DECLARE_GVL_CALL(call, GetCacheViewAuthenticPixels, view, x, y, 1, 1, exception);
    pixel = call.update(self).cleanup(destroy_cache_view, view).release(exception).keep_thread().run<decltype(pixel)>();
    check_cache_view_exception(view, exception);

    if (pixel)
    {
#if defined(IMAGEMAGICK_7)
        get_pixel_color(image, pixel, &old_color);

        SetPixelRed(image,   new_color.red,   pixel);
        SetPixelGreen(image, new_color.green, pixel);
        SetPixelBlue(image,  new_color.blue,  pixel);
        SetPixelAlpha(image, new_color.alpha, pixel);
        SetPixelBlack(image, new_color.black, pixel);
#else
        old_color = *pixel;
        indexes = GetCacheViewAuthenticIndexQueue(view);
        if (!image->matte)
        {
            old_color.opacity = OpaqueOpacity;
        }
        if (indexes && has_black)
        {
            old_black = GetPixelIndex(indexes);
        }

        SetPixelRed(pixel,     new_color.red);
        SetPixelGreen(pixel,   new_color.green);
        SetPixelBlue(pixel,    new_color.blue);
        SetPixelOpacity(pixel, new_color.opacity);
        if (indexes)
        {
            SetPixelIndex(indexes, new_color.black);
        }
#endif

        DECLARE_GVL_CALL(sync_call, SyncCacheViewAuthenticPixels, view, exception);
        sync_call.update(self).cleanup(destroy_cache_view, view).release(exception).keep_thread().run<void>();
        check_cache_view_exception(view, exception);
    }

    DestroyCacheView(view);
    DestroyExceptionInfo(exception);

#if defined(IMAGEMAGICK_7)
    return Pixel_from_PixelColor(&old_color);
#else
    return pixel_from_packet(&old_color, old_black);
#endif
}


/**
 * Get the "interpolate" field.
 *
 * @return [Magick::PixelInterpolateMethod] the interpolate field
 * @see Image#pixel_interpolation_method=
 */
VALUE
Image_pixel_interpolation_method(VALUE self)
{
    Image *image = rm_check_readable(self);
    return PixelInterpolateMethod_find(image->interpolate);
}


/**
 * Set the "interpolate" field.
 *
 * @param method [Magick::PixelInterpolateMethod] the interpolate field
 * @return [Magick::PixelInterpolateMethod] the given method
 * @see Image#pixel_interpolation_method
 */
VALUE
Image_pixel_interpolation_method_eq(VALUE self, VALUE method)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(method, image->interpolate, PixelInterpolateMethod);
    return method;
}


/**
 * Produce an image that looks like a Polaroid instant picture. If the image has a "Caption"
 * property, the value is used as a caption. The caption is drawn as it is: a %[...] or %x escape
 * in it is not replaced, and a caption that begins with '@' does not name a file to read. No
 * caption is drawn if the value is empty or has only line breaks. The caption must not be longer
 * than 1000 bytes. If a caption is drawn, neither must the "type:features" property.
 *
 * The following annotate attributes control the label rendering:
 * align, decorate, density, encoding, fill, font, font_family, font_stretch, font_style,
 * font_weight, gravity, pointsize, stroke, stroke_width, text_antialias, undercolor.
 *
 * @overload polaroid(angle = -5.0)
 *   @param angle [Numeric] The resulting image is rotated by this amount, measured in degrees.
 *
 * @overload polaroid(angle = -5.0)
 *   If present a block, optional arguments may be specified in a block associated with the method.
 *   These arguments control the shadow color and how the label is rendered.
 *   By default the shadow color is gray75. To specify a different shadow color,
 *   use options.shadow_color.
 *   To specify a different border color (that is, the color of the image border) use options.border_color.
 *   Both of these methods accept either a color name or a Pixel argument.
 *   @param angle [Numeric] The resulting image is rotated by this amount, measured in degrees.
 *   @yield [opt]
 *   @yieldparam opt [Magick::Image::PolaroidOptions]
 *
 * @return [Magick::Image] a new image
 * @raise [ArgumentError] if the caption is longer than 1000 bytes, or if a caption is drawn and
 *   the "type:features" property is longer than 1000 bytes
 */
VALUE
Image_polaroid(int argc, VALUE *argv, VALUE self)
{
    Image *image, *clone, *new_image;
    VALUE options;
    double angle = -5.0;
    MagickDraw *draw;
    ExceptionInfo *exception;
    const char *caption;
    VALUE escaped = Qnil;

    rm_check_readable(self);

    switch (argc)
    {
        case 1:
            angle = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    options = rm_polaroid_new();
    TypedData_Get_Struct(options, MagickDraw, &rm_draw_data_type, draw);

    image = rm_check_readable(self);
    // PolaroidImage measures the line from its start again for every character, and parses
    // the whole "type:features" each time.
    caption = rm_check_property_size(image, "Caption");
    // PolaroidImage uses uninitialized metrics if there is no character to measure.
    if (caption && caption[strspn(caption, "\n")] != '\0')
    {
        rm_check_property_size(image, "type:features");
        escaped = rm_escape_property_text(caption);
    }

    clone = rm_clone_image(image, self);
    clone->background_color = draw->shadow_color;
    clone->border_color = draw->info->border_color;
    // The caption is placed relative to the page.
    ResetImagePage(clone, "0x0+0+0");
    // ImageMagick 6 does not take the caption as an argument, it reads the property.
    if (caption)
    {
        rm_set_property(clone, "Caption", NIL_P(escaped) ? NULL : RSTRING_PTR(escaped));
        RB_GC_GUARD(escaped);
    }

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, PolaroidImage, clone, draw->info, rm_get_property(clone, "Caption"), angle, image->interpolate, exception);
    new_image = call.read(self).read(options).destroy(clone).release(exception).run<Image *>();
#else
    DECLARE_GVL_CALL(call, PolaroidImage, clone, draw->info, angle, exception);
    new_image = call.read(self).read(options).destroy(clone).release(exception).run<Image *>();
#endif
    DestroyImage(clone);
    // Do this before a warning is written, since another thread can destroy the image then.
    if (caption && new_image)
    {
        rm_set_property(new_image, "Caption", rm_get_property(image, "Caption"));
    }
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    RB_GC_GUARD(options);

    return rm_image_new(new_image);
}


/**
 * Reduces the image to a limited number of colors for a "poster" effect.
 *
 * @overload posterize(levels = 4, dither = false)
 *   @param levels [Numeric] number of color levels allowed in each channel
 *   @param dither [Boolean] If true, dither the image.
 *   @return a new image
 */
VALUE
Image_posterize(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickBooleanType dither = MagickFalse;
    unsigned long levels = 4;
#if defined(IMAGEMAGICK_7)
    DitherMethod dither_method;
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 2:
            dither = (MagickBooleanType) RTEST(argv[1]);
            /* fall through */
        case 1:
            levels = NUM2ULONG(argv[0]);
            /* fall through */
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    dither_method = dither ? RiemersmaDitherMethod : NoDitherMethod;
    DECLARE_GVL_CALL(call, PosterizeImage, new_image, levels, dither_method, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, PosterizeImage, new_image, levels, dither);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Creates an image that contains 9 small versions of the receiver image. The center image is the
 * unchanged receiver. The other 8 images are variations created by transforming the receiver
 * according to the specified preview type with varying parameters.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_preview(VALUE self, VALUE preview)
{
    Image *image, *new_image;
    PreviewType preview_type;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    VALUE_TO_ENUM(preview, preview_type, PreviewType);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, PreviewImage, image, preview_type, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Set the image profile. If "profile" is nil, deletes the profile. Otherwise "profile" must be a
 * string containing the specified profile, and "name" must be one of the profile formats of
 * ImageMagick's META coder (8BIM, APP1, EXIF, ICC, ICM, IPTC, XMP and their variants).
 *
 * @param name [String, nil] The profile name, or "*" to represent all the profiles in the image.
 * @param profile [String] The profile value, or nil to cause the profile to be removed.
 * @return [Magick::Image] self
 * @raise [ArgumentError] if "profile" is not nil and "name" is not a META profile format
 */
VALUE
Image_profile_bang(VALUE self, VALUE name, VALUE profile)
{

    if (profile == Qnil)
    {
        return Image_delete_profile(self, name);
    }
    else
    {
        name = rb_str_new_frozen(StringValue(name));
        set_profile(self, StringValueCStr(name), profile);
        RB_GC_GUARD(name);
        return self;
    }

}


/**
 * Get image quality.
 *
 * @return [Integer] the quality
 */
VALUE
Image_quality(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(quality, ulong);
}


/**
 * Return the image depth to the nearest Quantum (8, 16, or 32).
 *
 * @return [Integer] image depth
 */
VALUE
Image_quantum_depth(VALUE self)
{
    Image *image;
    unsigned long quantum_depth;

    image = rm_check_readable(self);
    quantum_depth = GetImageQuantumDepth(image, MagickFalse);

    return ULONG2NUM(quantum_depth);
}


/**
 * Performs the requested integer arithmetic operation on the selected channel of the image.
 * This method allows simple arithmetic operations on the component values of all pixels in an
 * image.
 * Of course, you could also do this in Ruby using get_pixels and store_pixels, or view, but
 * quantum_operator will be faster, especially for large numbers of pixels, since it does not need
 * to convert the pixels from C to Ruby.
 *
 * @overload quantum_operator(quantum_expression_op, rvalue, channel = Magick::AllChannels)
 *   @param quantum_expression_op [Magick::QuantumExpressionOperator] the operator
 *   @param rvalue [Numeric] the operation rvalue.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @return [Magick::Image] self
 */
VALUE
Image_quantum_operator(int argc, VALUE *argv, VALUE self)
{
    Image *image;
    QuantumExpressionOperator quantum_expression_op;
    MagickEvaluateOperator qop;
    double rvalue;
    ChannelType channel;
    ExceptionInfo *exception;

    image = rm_check_frozen(self);

    // The default channel is AllChannels
    channel = AllChannels;

    /*
        If there are 3 arguments, argument 2 is a ChannelType argument.
        Arguments 1 and 0 are required and are the rvalue and operator,
        respectively.
    */
    switch (argc)
    {
        case 3:
            VALUE_TO_ENUM(argv[2], channel, ChannelType);
            /* Fall through */
        case 2:
            rvalue = NUM2DBL(argv[1]);
            VALUE_TO_ENUM(argv[0], quantum_expression_op, QuantumExpressionOperator);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 or 3)", argc);
            break;
    }

    // Map QuantumExpressionOperator to MagickEvaluateOperator
    switch (quantum_expression_op)
    {
        default:
        case UndefinedQuantumOperator:
            qop = UndefinedEvaluateOperator;
            break;
        case AddQuantumOperator:
            qop = AddEvaluateOperator;
            break;
        case AndQuantumOperator:
            qop = AndEvaluateOperator;
            break;
        case DivideQuantumOperator:
            qop = DivideEvaluateOperator;
            break;
        case LShiftQuantumOperator:
            qop = LeftShiftEvaluateOperator;
            break;
        case MaxQuantumOperator:
            qop = MaxEvaluateOperator;
            break;
        case MinQuantumOperator:
            qop = MinEvaluateOperator;
            break;
        case MultiplyQuantumOperator:
            qop = MultiplyEvaluateOperator;
            break;
        case OrQuantumOperator:
            qop = OrEvaluateOperator;
            break;
        case RShiftQuantumOperator:
            qop = RightShiftEvaluateOperator;
            break;
        case SubtractQuantumOperator:
            qop = SubtractEvaluateOperator;
            break;
        case XorQuantumOperator:
            qop = XorEvaluateOperator;
            break;
        case PowQuantumOperator:
            qop = PowEvaluateOperator;
            break;
        case LogQuantumOperator:
            qop = LogEvaluateOperator;
            break;
        case ThresholdQuantumOperator:
            qop = ThresholdEvaluateOperator;
            break;
        case ThresholdBlackQuantumOperator:
            qop = ThresholdBlackEvaluateOperator;
            break;
        case ThresholdWhiteQuantumOperator:
            qop = ThresholdWhiteEvaluateOperator;
            break;
        case GaussianNoiseQuantumOperator:
            qop = GaussianNoiseEvaluateOperator;
            break;
        case ImpulseNoiseQuantumOperator:
            qop = ImpulseNoiseEvaluateOperator;
            break;
        case LaplacianNoiseQuantumOperator:
            qop = LaplacianNoiseEvaluateOperator;
            break;
        case MultiplicativeNoiseQuantumOperator:
            qop = MultiplicativeNoiseEvaluateOperator;
            break;
        case PoissonNoiseQuantumOperator:
            qop = PoissonNoiseEvaluateOperator;
            break;
        case UniformNoiseQuantumOperator:
            qop = UniformNoiseEvaluateOperator;
            break;
        case CosineQuantumOperator:
            qop = CosineEvaluateOperator;
            break;
        case SetQuantumOperator:
            qop = SetEvaluateOperator;
            break;
        case SineQuantumOperator:
            qop = SineEvaluateOperator;
            break;
        case AddModulusQuantumOperator:
            qop = AddModulusEvaluateOperator;
            break;
        case MeanQuantumOperator:
            qop = MeanEvaluateOperator;
            break;
        case AbsQuantumOperator:
            qop = AbsEvaluateOperator;
            break;
        case ExponentialQuantumOperator:
            qop = ExponentialEvaluateOperator;
            break;
        case MedianQuantumOperator:
            qop = MedianEvaluateOperator;
            break;
        case SumQuantumOperator:
            qop = SumEvaluateOperator;
            break;
        case RootMeanSquareQuantumOperator:
            qop = RootMeanSquareEvaluateOperator;
            break;
    }

    image = rm_check_frozen(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_MASK(image, channel);
    DECLARE_GVL_CALL(call, EvaluateImage, image, qop, rvalue, exception);
    call.update(self).restore_mask(image, channel_mask).release(exception).run<void>();
    END_CHANNEL_MASK(image);
#else
    DECLARE_GVL_CALL(call, EvaluateImageChannel, image, channel, qop, rvalue, exception);
    call.update(self).release(exception).run<void>();
#endif
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    return self;
}


/**
 * Analyzes the colors within a reference image and chooses a fixed number of colors to represent
 * the image. The goal of the algorithm is to minimize the difference between the input and output
 * image while minimizing the processing time.
 *
 * @overload quantize(number_colors = 256, colorspace = Magick::UndefinedColorspace, dither = Magick::RiemersmaDitherMethod, tree_depth = 0, measure_error = false)
 *   @param number_colors [Numeric] The maximum number of colors in the result image.
 *   @param colorspace [Magick::ColorspaceType] The colorspace to quantize in. The default quantizes
 *     an sRGB image in its own colorspace. RGBColorspace is linear RGB, so it gives a different
 *     result.
 *   @param dither [Magick::DitherMethod, Boolean] A DitherMethod value. true means
 *     Magick::RiemersmaDitherMethod and false means NoDitherMethod.
 *   @param tree_depth [Numeric] The tree depth to use while quantizing. The values 0 and 1 support
 *     automatic tree depth determination. The tree depth may be forced via values ranging from 2 to
 *     8. The ideal tree depth depends on the characteristics of the input image, and may be
 *     determined through experimentation.
 *   @param measure_error [Boolean] Set to true to calculate quantization errors when quantizing the
 *     image.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_quantize(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    QuantizeInfo quantize_info;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    GetQuantizeInfo(&quantize_info);

    switch (argc)
    {
        case 5:
            quantize_info.measure_error = (MagickBooleanType) RTEST(argv[4]);
        case 4:
            quantize_info.tree_depth = NUM2UINT(argv[3]);
        case 3:
            if (rb_obj_is_kind_of(argv[2], Class_DitherMethod))
            {
                VALUE_TO_ENUM(argv[2], quantize_info.dither_method, DitherMethod);
#if defined(IMAGEMAGICK_6)
                quantize_info.dither = (MagickBooleanType)(quantize_info.dither_method != NoDitherMethod);
#endif
            }
            else
            {
#if defined(IMAGEMAGICK_7)
                quantize_info.dither_method = RTEST(argv[2]) ? RiemersmaDitherMethod : NoDitherMethod;
#else
                quantize_info.dither = (MagickBooleanType) RTEST(argv[2]);
#endif
            }
        case 2:
            VALUE_TO_ENUM(argv[1], quantize_info.colorspace, ColorspaceType);
        case 1:
            quantize_info.number_colors = NUM2UINT(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 5)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, QuantizeImage, &quantize_info, new_image, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, QuantizeImage, &quantize_info, new_image);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Convert the angle of a radial blur, which is the width of the blur, so the sign is ignored.
 * ImageMagick before 7.1.2-36 and 6.9.13-61 never returns for a small negative angle, and the
 * OpenCL code of the later versions still calculates the steps in the same way.
 *
 * No Ruby usage (internal function)
 *
 * @param angle [Numeric] the angle (in degrees)
 * @return the absolute value of the angle
 */
static double
radial_blur_angle(VALUE angle)
{
    return std::fabs(NUM2DBL(angle));
}


/**
 * Applies a radial blur to the image.
 *
 * @param angle_obj [Numeric] the angle (in degrees), the sign is ignored
 * @return [Magick::Image] a new image
 */
VALUE
Image_radial_blur(VALUE self, VALUE angle_obj)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    double angle = radial_blur_angle(angle_obj);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, RotationalBlurImage, image, angle, exception);
#else
    DECLARE_GVL_CALL(call, radial_blur_image, image, DefaultChannels, angle, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Applies a radial blur to the selected image channels.
 *
 * @overload radial_blur_channel(angle, channel = Magick::AllChannels)
 *   @param angle [Numeric] the angle (in degrees), the sign is ignored
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload radial_blur_channel(angle, *channels)
 *   @param angle [Numeric] the angle (in degrees), the sign is ignored
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_radial_blur_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    ChannelType channels;
    double angle;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There must be 1 remaining argument.
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (0 for 1 or more)");
    }
    else if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    angle = radial_blur_angle(argv[0]);
    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, RotationalBlurImage, masked, angle, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, radial_blur_image, image, channels, angle, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


#if defined(IMAGEMAGICK_7) || defined(MAGICKCORE_HDRI_SUPPORT)
// Read the thresholds as RandomThresholdImageChannel of ImageMagick 6 does, and
// return whether they ask for an ordered dither. ImageMagick 7 leaves this to
// the caller.
static bool
read_random_thresholds(const char *thresholds, double *min_threshold, double *max_threshold)
{
    GeometryInfo geometry_info;
    MagickStatusType flags;

    flags = ParseGeometry(thresholds, &geometry_info);
    *min_threshold = geometry_info.rho;
    *max_threshold = (flags & SigmaValue) ? geometry_info.sigma : *min_threshold;
    if (strchr(thresholds, '%'))
    {
        *min_threshold *= 0.01 * QuantumRange;
        *max_threshold *= 0.01 * QuantumRange;
        return false;
    }
    return (*max_threshold == *min_threshold || *max_threshold == 1) && *min_threshold <= 8;
}
#endif


/**
 * Changes the value of individual pixels based on the intensity of each pixel compared to a random
 * threshold. The result is a low-contrast, two color image.
 *
 * @overload random_threshold_channel(geometry_str, channel = Magick::AllChannels)
 *   @param geometry_str [Magick::Geometry, String] A geometry string containing LOWxHIGH thresholds.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload random_threshold_channel(geometry_str, *channels)
 *   @param geometry_str [Magick::Geometry, String] A geometry string containing LOWxHIGH thresholds.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 * @see https://www.imagemagick.org/Magick++/Geometry.html
 */
VALUE
Image_random_threshold_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    char *thresholds;
    VALUE geom_str;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    channels = extract_channels(&argc, argv);

    // There must be 1 remaining argument.
    if (argc == 0)
    {
        rb_raise(rb_eArgError, "missing threshold argument");
    }
    else if (argc > 1)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    // Accept any argument that has a to_s method.
    geom_str = rb_str_new_frozen(rb_String(argv[0]));
    thresholds = StringValueCStr(geom_str);

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    {
        double min_threshold, max_threshold;
        bool ordered = read_random_thresholds(thresholds, &min_threshold, &max_threshold);

        BEGIN_CHANNEL_MASK(new_image, channels);
        if (ordered)
        {
            ordered_dither_image(self, new_image, thresholds, exception);
        }
        else
        {
            DECLARE_GVL_CALL(call, RandomThresholdImage, new_image, min_threshold, max_threshold, exception);
            call.read(self).destroy(new_image).release(exception).run<void>();
        }
        END_CHANNEL_MASK(new_image);
    }
#else
    DECLARE_GVL_CALL(call, RandomThresholdImageChannel, new_image, channels, thresholds, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
#if defined(MAGICKCORE_HDRI_SUPPORT)
    {
        double min_threshold, max_threshold;

        if (read_random_thresholds(thresholds, &min_threshold, &max_threshold))
        {
            clamp_dithered_image(self, new_image, channels, exception);
        }
    }
#endif
#endif
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(geom_str);

    return rm_image_new(new_image);
}


/**
 * Create a simulated three-dimensional button-like effect by lightening and darkening the edges of
 * the image. The "width" and "height" arguments define the width of the vertical and horizontal
 * edge of the effect. If "raised" is true, creates a raised effect, otherwise a lowered effect.
 *
 * @overload raise(width = 6, height = 6, raised = true)
 *   @param width [Numeric] The width of the raised edge in pixels.
 *   @param height [Numeric] The height of the raised edge in pixels.
 *   @param raised [Boolean] If true, the image is raised, otherwise lowered.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_raise(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    RectangleInfo rect;
    MagickBooleanType raised = MagickTrue;      // default
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    memset(&rect, 0, sizeof(rect));
    rect.width = 6;         // default
    rect.height = 6;        // default

    image = rm_check_readable(self);
    switch (argc)
    {
        case 3:
            raised = (MagickBooleanType)RTEST(argv[2]);
        case 2:
            rect.height = NUM2ULONG(argv[1]);
        case 1:
            rect.width = NUM2ULONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 3)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, RaiseImage, new_image, &rect, raised, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, RaiseImage, new_image, &rect, raised);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Call ReadImage.
 *
 * @param file_arg [File, String] the file containing image data or file name
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [Array<Magick::Image>] an array of 1 or more new image objects
 */
VALUE
Image_read(VALUE klass, VALUE file_arg)
{
    return rd_image(klass, file_arg, GVL_FUNC(ReadImage));
}


/**
 * Called when `rm_obj_to_s' raised an exception.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the bad arg given
 * @return 0
 */
static VALUE
file_arg_rescue(VALUE arg, VALUE raised_exc ATTRIBUTE_UNUSED)
{
    rb_raise(rb_eTypeError, "argument must be path name or open file (%s given)",
             rb_class2name(CLASS_OF(arg)));
}


// aliases for common use of structure types; PingImage, ReadImage
typedef GVL_STRUCT_TYPE(PingImage) GVL_STRUCT_TYPE(rd_image);

/**
 * Fill in the parts that a pinged palette image can lack. Without them, functions of ImageMagick
 * such as GetImageDepth and GetNumberColors crash.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - The TGA and XWD readers set the number of colors, but do not store the colormap.
 *   - Some readers of ImageMagick 6 change the storage class after they open the pixel cache, so
 *     the cache has no indexes.
 *   - A reader of ImageMagick 6 can leave an error in the image that a ping ignores. So the
 *     exception of the image is only checked after a failure.
 *
 * @param images the images that ImageMagick returned, or NULL
 */
static void
complete_pinged_images(Image *images)
{
    for (Image *image = images; image; image = GetNextImageInList(image))
    {
        if (image->storage_class == PseudoClass && !image->colormap)
        {
#if defined(IMAGEMAGICK_7)
            ExceptionInfo *exception = AcquireExceptionInfo();
            AcquireImageColormap(image, image->colors, exception);
            rm_check_exception(exception, images, DestroyOnError);
            DestroyExceptionInfo(exception);
#else
            if (!AcquireImageColormap(image, image->colors))
            {
                rm_check_image_exception(images, DestroyOnError);
            }
#endif

            // The real colors are unknown. These 8-bit grays give the depth that most of the files have.
            for (size_t i = 0; i < image->colors; i++)
            {
                PixelColor *color = &image->colormap[i];
                color->red = color->green = color->blue = (Quantum)(i % 256 * (QuantumRange / 255));
            }
        }

#if !defined(IMAGEMAGICK_7)
        if (GetImagePixelCacheType(image) == PingCache && !SetImageStorageClass(image, image->storage_class))
        {
            rm_check_image_exception(images, DestroyOnError);
        }
#endif
    }
}


/**
 * Transform arguments, call either ReadImage or PingImage.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Yields to a block to get Image::Info attributes before calling
 *     Read/PingImage
 *
 * @param klass the Ruby class for an Image
 * @param file the file containing image data
 * @param reader which image reader to use (ReadImage or PingImage)
 * @return an array of 1 or more new image objects
 * @see Image_read
 * @see Image_ping
 * @see array_from_images
 */

#if defined(__APPLE__) || defined(__FreeBSD__)
static void
sig_handler(int sig ATTRIBUTE_UNUSED)
{
}

// Reads can overlap on the worker threads of a Fiber scheduler and in Ractors.
// The handler is process-wide, so the first read swaps it and the last one
// restores it unless trap replaced it. The lock changes the count and the
// handler together.
static std::mutex sigchld_lock;
static int sigchld_reads;
static struct sigaction sigchld_previous;

static void
swap_sigchld(void)
{
    struct sigaction act;
    int err = 0;

    act.sa_handler = sig_handler;
    act.sa_flags = SA_RESTART;
    sigemptyset(&act.sa_mask);

    {
        std::lock_guard<std::mutex> guard(sigchld_lock);

        if (sigchld_reads == 0 && sigaction(SIGCHLD, &act, &sigchld_previous) < 0)
        {
            err = errno;
        }
        else
        {
            sigchld_reads++;
        }
    }
    if (err)
    {
        rb_syserr_fail(err, "sigaction");
    }
}

static VALUE
restore_sigchld(VALUE arg ATTRIBUTE_UNUSED)
{
    int err = 0;

    {
        std::lock_guard<std::mutex> guard(sigchld_lock);

        if (--sigchld_reads == 0)
        {
            struct sigaction current;

            if (sigaction(SIGCHLD, NULL, &current) < 0)
            {
                err = errno;
            }
            // Keep a handler that trap set during the reads. Restore over SIG_IGN too:
            // trap returns nil while sig_handler is installed, and on Ruby 3.3 and later
            // setting that nil back installs SIG_IGN.
            else if ((current.sa_handler == sig_handler || current.sa_handler == SIG_IGN)
                     && sigaction(SIGCHLD, &sigchld_previous, NULL) < 0)
            {
                err = errno;
            }
        }
    }
    if (err)
    {
        rb_syserr_fail(err, "sigaction");
    }
    return Qnil;
}
#endif

typedef struct
{
    gvl_function_t *fp;
    GVL_STRUCT_TYPE(rd_image) *args;
    Info *info;
    VALUE info_obj;
    ExceptionInfo *exception;
} rd_image_call_t;

static VALUE
rd_image_call(VALUE arg)
{
    rd_image_call_t *call = (rd_image_call_t *)arg;
    Image *images;

    rm_gvl_call gvl_call(call->fp, call->args);
    images = gvl_call.read(call->info_obj).release(call->exception).keep_thread(call->info->file != NULL).run<Image *>();
    return (VALUE)images;
}

static VALUE
rd_image(VALUE klass ATTRIBUTE_UNUSED, VALUE file, gvl_function_t fp)
{
    char *filename;
    size_t filename_l;
    Info *info;
    VALUE info_obj;
    Image *images;
    ExceptionInfo *exception;

    // Create a new Info structure for this read/ping
    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    if (TYPE(file) == T_FILE)
    {
        rb_io_t *fptr;

        // Ensure file is open - raise error if not
        GetOpenFile(file, fptr);
        rb_io_check_readable(fptr);
        SetImageInfoFile(info, rb_io_stdio_file(fptr));
    }
    else
    {
        // Convert arg to string. If an exception occurs raise an error condition.
        file = rb_rescue(RESCUE_FUNC(rb_String), file, RESCUE_EXCEPTION_HANDLER_FUNC(file_arg_rescue), file);

        filename = rm_path2cstr(&file, &filename_l);
        filename_l = min(filename_l, MaxTextExtent-1);
        if (filename_l == 0)
        {
            rb_raise(rb_eArgError, "invalid path");
        }

        memcpy(info->filename, filename, (size_t)filename_l);
        info->filename[filename_l] = '\0';
        SetImageInfoFile(info, NULL);
    }

    exception = AcquireExceptionInfo();

    GVL_STRUCT_TYPE(rd_image) args = { info, exception };
    rd_image_call_t call = { fp, &args, info, info_obj, exception };
#if defined(__APPLE__) || defined(__FreeBSD__)
    // Restore the handler even if the scheduler raises into this fiber
    swap_sigchld();
    images = (Image *)rb_ensure(rd_image_call, (VALUE)&call, restore_sigchld, Qnil);
#else
    images = (Image *)rd_image_call((VALUE)&call);
#endif

    rm_check_exception(exception, images, DestroyOnError);
    DestroyExceptionInfo(exception);

    rm_ensure_result(images);
    if (fp == GVL_FUNC(PingImage))
    {
        complete_pinged_images(images);
    }

    rm_set_option_artifacts(images, info);

    RB_GC_GUARD(info_obj);

    return array_from_synced_images(images, info);
}


/**
 * Use this method to translate, scale, shear, or rotate image colors. Although you can use variable
 * sized matrices, typically you use a 5x5 for an RGBA image and a 6x6 for CMYKA. Populate the last
 * row with normalized values to translate.
 *
 * @param color_matrix [Array<Numeric>] An array of Float values representing the recolor matrix.
 * @return [Magick::Image] a new image
 */
VALUE
Image_recolor(VALUE self, VALUE color_matrix)
{
    Image *image, *new_image;
    unsigned long order;
    unsigned long x, len;
    VALUE values_buf;
    double *values, *matrix;
    ExceptionInfo *exception;
    KernelInfo *kernel_info;

    image = rm_check_readable(self);
    color_matrix = rm_check_ary_type(color_matrix);

    len = RARRAY_LEN(color_matrix);
    values = ALLOCV_N(double, values_buf, len);

    for (x = 0; x < len; x++)
    {
        VALUE element = rb_ary_entry(color_matrix, x);
        if (!rm_check_num2dbl(element))
        {
            rb_raise(rb_eTypeError, "type mismatch: %s given", rb_class2name(CLASS_OF(element)));
        }
        values[x] = NUM2DBL(element);
    }

    image = rm_check_readable(self);

    // Allocate color matrix from Ruby's memory
    matrix = ALLOC_N(double, len);
    memcpy(matrix, values, len * sizeof(double));
    ALLOCV_END(values_buf);
    order = (unsigned long)sqrt((double)len);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    kernel_info = AcquireKernelInfo(NULL, exception);
    if (rm_should_raise_exception(exception, RetainExceptionRetention))
    {
        if (kernel_info != (KernelInfo *) NULL)
        {
            DestroyKernelInfo(kernel_info);
        }
        xfree((void *)matrix);
        rm_raise_exception(exception);
    }
#else
    kernel_info = AcquireKernelInfo(NULL);
#endif
    if (kernel_info == (KernelInfo *) NULL)
    {
        xfree((void *) matrix);
        DestroyExceptionInfo(exception);
        rb_raise(rb_eNoMemError, "not enough memory to initialize KernelInfo");
    }
    kernel_info->width = order;
    kernel_info->height = order;
    kernel_info->values = (double *) matrix;

    DECLARE_GVL_CALL(call, ColorMatrixImage, image, kernel_info, exception);
    new_image = call.read(self).cleanup(destroy_color_matrix, kernel_info).release(exception).run<Image *>();
    kernel_info->values = (double *) NULL;
    DestroyKernelInfo(kernel_info);
    xfree((void *) matrix);

    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Read a Base64-encoded image.
 *
 * @param content [String] the content
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [Array<Magick::Image>] an array of new images
 */
VALUE
Image_read_inline(VALUE self ATTRIBUTE_UNUSED, VALUE content)
{
    VALUE info_obj;
    Image *images;
    ImageInfo *info;
    char *image_data;
    size_t x, image_data_l;
    unsigned char *blob;
    size_t blob_l;
    ExceptionInfo *exception;

    content = rb_str_new_frozen(StringValue(content));
    image_data = rm_str2cstr(&content, &image_data_l);

    // Search for a comma. If found, we'll set the start of the
    // image data just following the comma. Otherwise we'll assume
    // the image data starts with the first byte.
    for (x = 0; x < image_data_l; x++)
    {
        if (image_data[x] == ',')
        {
            break;
        }
    }
    if (x < image_data_l)
    {
        image_data += x + 1;
    }

    // Create a new Info structure for this read. About the
    // only useful attribute that can be set is `format'.
    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    DECLARE_GVL_CALL(decode_call, Base64Decode, image_data, &blob_l);
    blob = decode_call.free_result().run<unsigned char *>();
    if (blob_l == 0)
    {
        magick_free((void *)blob);
        rb_raise(rb_eArgError, "can't decode image");
    }

    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(read_call, BlobToImage, info, blob, blob_l, exception);
    images = read_call.read(info_obj).relinquish(blob).release(exception).run<Image *>();
    magick_free((void *)blob);

    rm_check_exception(exception, images, DestroyOnError);
    DestroyExceptionInfo(exception);

    rm_ensure_result(images);
    rm_set_option_artifacts(images, info);

    RB_GC_GUARD(info_obj);
    RB_GC_GUARD(content);

    return array_from_synced_images(images, info);
}


/**
 * Delete the properties whose names begin with "fx:" from images. The names can come from an image
 * file.
 *
 * No Ruby usage (internal function)
 *
 * @param images the images
 */
static void
delete_fx_properties(Image *images ATTRIBUTE_UNUSED)
{
#if defined(IMAGEMAGICK_6)
    // ImageMagick 6 evaluates such a name every time the property is read, even if the image
    // has a value for it. Some encoders, such as PNG and MIFF, read all the properties, so a
    // name such as "fx:while(1,1)" would keep them busy for good.
    for (Image *image = images; image; image = GetNextImageInList(image))
    {
        const char *property;

        ResetImagePropertyIterator(image);
        while ((property = GetNextImageProperty(image)))
        {
            if (LocaleNCompare(property, "fx:", 3) == 0)
            {
                DeleteImageProperty(image, property);
            }
        }
    }
#endif
}


/**
 * Convert a list of images to an array of Image objects.
 *
 * No Ruby usage (internal function)
 *
 * @param images the images
 * @return array of images
 */
static VALUE
array_from_images(Image *images)
{
    VALUE image_obj, image_ary;
    Image *image;

    // Orphan the image, create an Image object, add it to the array.

    image_ary = rb_ary_new();
    while (images)
    {
        image = RemoveFirstImageFromList(&images);
        image_obj = rm_image_wrap(image);
        rb_ary_push(image_ary, image_obj);
    }

    RB_GC_GUARD(image_obj);
    RB_GC_GUARD(image_ary);

    return image_ary;
}


struct SyncImageOptions_Args
{
    Image *images;
    Info *info;
    VALUE image_ary;
};


static VALUE
sync_image_options_protected(VALUE arg)
{
    struct SyncImageOptions_Args *args = (struct SyncImageOptions_Args *)arg;

    rm_sync_image_options(args->images, args->info, args->image_ary);
    return Qnil;
}


static VALUE
array_from_synced_images(Image *images, Info *info)
{
    VALUE image_ary;
    int state = 0;

    delete_fx_properties(images);

    image_ary = rb_ary_new();
    for (Image *image = images; image; image = GetNextImageInList(image))
    {
        rb_ary_push(image_ary, rm_image_wrap(image));
    }

    struct SyncImageOptions_Args args = { images, info, image_ary };
    rb_protect(sync_image_options_protected, (VALUE)&args, &state);
    rm_split(images);
    if (state)
    {
        rb_jump_tag(state);
    }

    RB_GC_GUARD(image_ary);

    return image_ary;
}


/**
 * Smooth the contours of an image while still preserving edge information.
 *
 * @param radius [Numeric] A neighbor is defined by radius. Use a radius of 0 and reduce_noise
 *   selects a suitable radius for you.
 * @return [Magick::Image] a new image
 */
VALUE
Image_reduce_noise(VALUE self, VALUE radius)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    size_t radius_size = NUM2SIZET(radius);

    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, StatisticImage, image, NonpeakStatistic, radius_size, radius_size, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Reduce the number of colors in img to the colors used by remap_image. The colors are dithered
 * over the image as necessary with the dither method, which is RiemersmaDitherMethod by default.
 * With NoDitherMethod, the closest color (in RGB colorspace) is selected to replace that pixel in
 * the image.
 *
 * @overload remap(remap_image, dither_method = Magick::RiemersmaDitherMethod)
 *   @param remap_image [Magick::Image, Magick::ImageList] The reference image or imagelist. If an
 *     imagelist, uses the current image.
 *   @param dither_method [Magick::DitherMethod] the dither method
 *   @return self
 */
VALUE
Image_remap(int argc, VALUE *argv, VALUE self)
{
    Image *image, *remap_image;
    VALUE remap_obj;
    QuantizeInfo quantize_info;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

    GetQuantizeInfo(&quantize_info);

    switch (argc)
    {
        case 2:
            VALUE_TO_ENUM(argv[1], quantize_info.dither_method, DitherMethod);
#if defined(IMAGEMAGICK_6)
            quantize_info.dither = MagickTrue;
#endif
            break;
        case 1:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    remap_obj = rm_cur_image(argv[0]);
    remap_image = rm_check_readable(remap_obj);
    image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, RemapImage, &quantize_info, image, remap_image, exception);
    call.update(self).read(remap_obj).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, RemapImage, &quantize_info, image, remap_image);
    call.update(self).read(remap_obj).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    RB_GC_GUARD(remap_obj);

    return self;
}


/**
 * Get the type of rendering intent.
 *
 * @return [Magick::RenderingIntent] the rendering intent
 */
VALUE
Image_rendering_intent(VALUE self)
{
    Image *image = rm_check_readable(self);
    return RenderingIntent_find(image->rendering_intent);
}


/**
 * Set the type of rendering intent..
 *
 * @param ri [Magick::RenderingIntent] the rendering intent
 * @return [Magick::RenderingIntent] the given value
 */
VALUE
Image_rendering_intent_eq(VALUE self, VALUE ri)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(ri, image->rendering_intent, RenderingIntent);
    return ri;
}


#if defined(IMAGEMAGICK_7)
/**
 * Return the image to resize or resample with the given blur factor.
 *
 * ImageMagick 7 dropped the blur argument of ResizeImage() and ResampleImage(). Their filter
 * reads the factor from the "filter:blur" artifact instead, as ImageMagick 6 did on top of the
 * argument, so the factor is set there, multiplied by any "filter:blur" the image already has.
 * A factor of 1.0 leaves the filter as it is.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param self the Image object that holds image
 * @param blur the blur factor: > 1.0 blurs and < 1.0 sharpens
 * @return the image itself when blur is 1.0, otherwise a clone that shares its pixels and has
 *   the artifact set, which the caller destroys
 */
static Image*
image_with_filter_blur(Image* image, VALUE self, double blur)
{
    Image *clone;
    const char *artifact;
    char value[MaxTextExtent];

    if (blur == 1.0)
    {
        return image;
    }

    artifact = GetImageArtifact(image, "filter:blur");
    if (artifact)
    {
        blur *= InterpretLocaleValue(artifact, (char **)NULL);
    }
    snprintf(value, sizeof(value), "%.17g", blur);

    clone = rm_clone_image(image, self);
    if (!SetImageArtifact(clone, "filter:blur", value))
    {
        DestroyImage(clone);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }
    return clone;
}
#endif


/**
 * Resample image to specified horizontal resolution, vertical resolution,
 * filter and blur factor.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_resample
 * @see Image_resample_bang
 */
static VALUE
resample(int bang, int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    FilterType filter;
    double x_resolution, y_resolution, blur;
    double width, height;
    ExceptionInfo *exception;

    image = rm_image_get(self);

    // Set up defaults
    filter  = image->filter;
#if defined(IMAGEMAGICK_7)
    blur    = 1.0;
#else
    blur    = image->blur;
#endif
    x_resolution = 72.0;
    y_resolution = 72.0;

    switch (argc)
    {
        case 4:
            blur = NUM2DBL(argv[3]);
        case 3:
            VALUE_TO_ENUM(argv[2], filter, FilterType);
        case 2:
            y_resolution = NUM2DBL(argv[1]);
            if (y_resolution < 0.0)
            {
                rb_raise(rb_eArgError, "invalid y_resolution value (%lf given)", y_resolution);
            }
        case 1:
            x_resolution = NUM2DBL(argv[0]);
            if (x_resolution < 0.0)
            {
                rb_raise(rb_eArgError, "invalid x_resolution value (%lf given)", x_resolution);
            }
            if (argc == 1)
            {
                y_resolution = x_resolution;
            }
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
#if defined(IMAGEMAGICK_7)
            width = (x_resolution * image->columns /
                        (image->resolution.x == 0.0 ? 72.0 : image->resolution.x) + 0.5);
            height = (y_resolution * image->rows /
                         (image->resolution.y == 0.0 ? 72.0 : image->resolution.y) + 0.5);
#else
            width = (x_resolution * image->columns /
                        (image->x_resolution == 0.0 ? 72.0 : image->x_resolution) + 0.5);
            height = (y_resolution * image->rows /
                         (image->y_resolution == 0.0 ? 72.0 : image->y_resolution) + 0.5);
#endif
            if (width > (double)ULONG_MAX || height > (double)ULONG_MAX)
            {
                rb_raise(rb_eRangeError, "resampled image too big");
            }
            break;
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 4)", argc);
            break;
    }

#if defined(IMAGEMAGICK_7)
    // Before AcquireExceptionInfo(), since it can raise
    Image *source = image_with_filter_blur(image, self, blur);
#endif
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, ResampleImage, source, x_resolution, y_resolution, filter, exception);
    bang ? call.update(self) : call.read(self);
    if (source != image)
    {
        call.destroy(source);
    }
    new_image = call.release(exception).run<Image *>();
    if (source != image)
    {
        if (new_image)
        {
            restore_artifact(new_image, image, "filter:blur");
        }
        DestroyImage(source);
    }
#else
    DECLARE_GVL_CALL(call, ResampleImage, image, x_resolution, y_resolution, filter, blur, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }
    return rm_image_new(new_image);
}

/**
 * Resample image to specified horizontal resolution, vertical resolution, filter and blur factor.
 *
 * Resize the image so that its rendered size remains the same as the original at the specified
 * target resolution. For example, if a 300 DPI image renders at 3 inches by 2 inches on a 300 DPI
 * device, when the image has been resampled to 72 DPI, it will render at 3 inches by 2 inches on a
 * 72 DPI device. Note that only a small number of image formats (e.g. JPEG, PNG, and TIFF) are
 * capable of storing the image resolution. For formats which do not support an image resolution,
 * the original resolution of the image must be specified via the density attribute prior to
 * specifying the resample resolution.
 *
 * @overload resample(x_resolution = 72.0, y_resolution = x_resolution, filter = self.filter, blur = 1.0)
 *   @param x_resolution [Numeric] the target horizontal resolution.
 *   @param y_resolution [Numeric] the target vertical resolution.
 *   @param filter [Magick::FilterType] the filter type
 *   @param blur [Numeric] the blur factor of the filter: > 1.0 blurs and < 1.0 sharpens
 *   @return [Magick::Image] a new image
 *   @see Image#resample!
 */
VALUE
Image_resample(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return resample(False, argc, argv, self);
}


/**
 * Resample image to specified horizontal resolution, vertical resolution, filter and blur factor.
 * In-place form of {Image#resample}.
 *
 * @overload resample!(x_resolution = 72.0, y_resolution = x_resolution, filter = self.filter, blur = 1.0)
 *   @param x_resolution [Numeric] the target horizontal resolution.
 *   @param y_resolution [Numeric] the target vertical resolution.
 *   @param filter [Magick::FilterType] the filter type
 *   @param blur [Numeric] the blur factor of the filter: > 1.0 blurs and < 1.0 sharpens
 *   @return [Magick::Image] self
 *   @see Image#resample
 */
VALUE
Image_resample_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return resample(True, argc, argv, self);
}


/**
 * Scale an image to the desired dimensions using the specified filter and blur
 * factor.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_resize
 * @see Image_resize_bang
 */
static VALUE
resize(int bang, int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double scale_arg;
    FilterType filter;
    unsigned long rows, columns;
    double blur, drows, dcols;
    ExceptionInfo *exception;

    image = rm_image_get(self);

    // Set up defaults
    filter  = image->filter;
#if defined(IMAGEMAGICK_7)
    blur    = 1.0;
#else
    blur    = image->blur;
#endif
    rows    = image->rows;
    columns = image->columns;

    switch (argc)
    {
        case 4:
            blur = NUM2DBL(argv[3]);
        case 3:
            VALUE_TO_ENUM(argv[2], filter, FilterType);
        case 2:
            rows = NUM2ULONG(argv[1]);
            columns = NUM2ULONG(argv[0]);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            if (columns == 0 || rows == 0)
            {
                rb_raise(rb_eArgError, "invalid result dimension (%lu, %lu given)", columns, rows);
            }
            break;
        case 1:
            scale_arg = NUM2DBL(argv[0]);
            if (scale_arg < 0.0)
            {
                rb_raise(rb_eArgError, "invalid scale_arg value (%g given)", scale_arg);
            }
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            drows = scale_arg * image->rows + 0.5;
            dcols = scale_arg * image->columns + 0.5;
            if (drows > (double)ULONG_MAX || dcols > (double)ULONG_MAX)
            {
                rb_raise(rb_eRangeError, "resized image too big");
            }
            rows = (unsigned long) drows;
            columns = (unsigned long) dcols;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 4)", argc);
            break;
    }

#if defined(IMAGEMAGICK_7)
    // Before AcquireExceptionInfo(), since it can raise
    Image *source = image_with_filter_blur(image, self, blur);
#endif
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, ResizeImage, source, columns, rows, filter, exception);
    bang ? call.update(self) : call.read(self);
    if (source != image)
    {
        call.destroy(source);
    }
    new_image = call.release(exception).run<Image *>();
    if (source != image)
    {
        if (new_image)
        {
            restore_artifact(new_image, image, "filter:blur");
        }
        DestroyImage(source);
    }
#else
    DECLARE_GVL_CALL(call, ResizeImage, image, columns, rows, filter, blur, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }
    return rm_image_new(new_image);
}


/**
 * Scale an image to the desired dimensions using the specified filter and blur factor.
 *
 * @overload resize(scale)
 *   @param scale [Numeric] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver. The scale factor 0.5 makes the new image 50% of the size of the receiver.
 *
 * @overload resize(cols, rows, filter, blur)
 *   @param cols [Numeric] The desired width
 *   @param rows [Numeric] The desired height.
 *   @param filter [Magick::FilterType] the filter type
 *   @param blur [Numeric] the blur factor of the filter: > 1.0 blurs and < 1.0 sharpens
 *
 * @return [Magick::Image] a new image
 * @see Image#resize!
 */
VALUE
Image_resize(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return resize(False, argc, argv, self);
}


/**
 * Scale an image to the desired dimensions using the specified filter and blur factor.
 * In-place form of {Image#resize}.
 *
 * @overload resize!(scale)
 *   @param scale [Numeric] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver. The scale factor 0.5 makes the new image 50% of the size of the receiver.
 *
 * @overload resize!(cols, rows, filter, blur)
 *   @param cols [Numeric] The desired width
 *   @param rows [Numeric] The desired height.
 *   @param filter [Magick::FilterType] the filter type
 *   @param blur [Numeric] the blur factor of the filter: > 1.0 blurs and < 1.0 sharpens
 *
 * @return [Magick::Image] self
 * @see Image#resize!
 */
VALUE
Image_resize_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return resize(True, argc, argv, self);
}


/**
 * Offset an image as defined by x_offset and y_offset.
 *
 * @param x_offset [Numeric] the x offset
 * @param y_offset [Numeric] the y offset
 * @return [Magick::Image] a new image
 */
VALUE
Image_roll(VALUE self, VALUE x_offset, VALUE y_offset)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    ssize_t x = NUM2LONG(x_offset);
    ssize_t y = NUM2LONG(y_offset);

    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, RollImage, image, x, y, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Rotate the image.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_rotate
 * @see Image_rotate_bang
 */
static VALUE
rotate(int bang, int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double degrees;
    char *arrow;
    size_t arrow_l;
    ExceptionInfo *exception;

    image = rm_image_get(self);

    switch (argc)
    {
        case 2:
            arrow = rm_str2cstr(&argv[1], &arrow_l);
            if (arrow_l != 1 || (*arrow != '<' && *arrow != '>'))
            {
                rb_raise(rb_eArgError, "second argument must be '<' or '>', '%" PRIsVALUE "' given", argv[1]);
            }
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            if (*arrow == '>' && image->columns <= image->rows)
            {
                return Qnil;
            }
            if (*arrow == '<' && image->columns >= image->rows)
            {
                return Qnil;
            }
        case 1:
            degrees = NUM2DBL(argv[0]);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, RotateImage, image, degrees, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }
    return rm_image_new(new_image);
}


/**
 * Rotate the receiver by the specified angle. Positive angles rotate clockwise while negative
 * angles rotate counter-clockwise. New pixels introduced by the rotation are the same color as the
 * current background color. Set the background color to "none" to make the new pixels transparent
 * black.
 *
 * @overload rotate(degrees)
 *   @param degrees [Numeric] The number of degrees to rotate the image.
 *
 * @overload rotate(degrees, qualifier)
 *   @param degrees [Numeric] The number of degrees to rotate the image.
 *   @param qualifier [String] If present, either ">" or "<". If ">", rotates the image only if the
 *     image's width exceeds its height. If "<" rotates the image only if its height exceeds its
 *     width. If this argument is omitted the image is always rotated.
 *
 * @return [Magick::Image, nil] a new image, or nil if the image does not meet the qualifier
 * @see Image#rotate!
 */
VALUE
Image_rotate(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return rotate(False, argc, argv, self);
}


/**
 * Rotate the image.
 * In-place form of {Image#rotate}.
 *
 * @overload rotate!(degrees)
 *   @param degrees [Numeric] The number of degrees to rotate the image.
 *
 * @overload rotate!(degrees, qualifier)
 *   @param degrees [Numeric] The number of degrees to rotate the image.
 *   @param qualifier [String] If present, either ">" or "<". If ">", rotates the image only if the
 *     image's width exceeds its height. If "<" rotates the image only if its height exceeds its
 *     width. If this argument is omitted the image is always rotated.
 *
 * @return [Magick::Image, nil] self, or nil if the image does not meet the qualifier
 * @see Image#rotate!
 */
VALUE
Image_rotate_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return rotate(True, argc, argv, self);
}


/**
 * Return image rows.
 *
 * @return [Integer] the image rows
 */
VALUE
Image_rows(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(rows, int);
}


/**
 * Scale an image to the desired dimensions with pixel sampling. Unlike other scaling methods, this
 * method does not introduce any additional color into the scaled image.
 *
 * @overload sample(scale)
 *   @param scale [Numeric] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver. The scale factor 0.5 makes the new image 50% of the size of the receiver.
 *
 * @overload sample(cols, rows)
 *   @param cols [Numeric] The desired width.
 *   @param rows [Numeric] The desired height.
 *
 * @return [Magick::Image] a new image
 * @see Image#sample!
 */
VALUE
Image_sample(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return scale(False, argc, argv, self, GVL_FUNC(SampleImage));
}


/**
 * Scale an image to the desired dimensions with pixel sampling.
 * In-place form of {Image#sample}.
 *
 * @overload sample!(scale)
 *   @param scale [Numeric] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver. The scale factor 0.5 makes the new image 50% of the size of the receiver.
 *
 * @overload sample!(cols, rows)
 *   @param cols [Numeric] The desired width.
 *   @param rows [Numeric] The desired height.
 *
 * @return [Magick::Image] self
 * @see Image#sample
 */
VALUE
Image_sample_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return scale(True, argc, argv, self, GVL_FUNC(SampleImage));
}


/**
 * Change the size of an image to the given dimensions.
 *
 * @overload scale(scale)
 *   @param scale [Float] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver. The scale factor 0.5 makes the new image 50% of the size of the receiver.
 *
 * @overload scale(cols, rows)
 *   @param cols [Numeric] The desired width.
 *   @param rows [Numeric] The desired height.
 *
 * @return [Magick::Image] a new image
 * @see Image#sample
 * @see Image#scale!
 */
VALUE
Image_scale(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return scale(False, argc, argv, self, GVL_FUNC(ScaleImage));
}


/**
 * Change the size of an image to the given dimensions.
 * In-place form of {Image#scale}.
 *
 * @overload scale!(scale)
 *   @param scale [Float] You can use this argument instead of specifying the desired width and
 *     height. The percentage size change. For example, 1.25 makes the new image 125% of the size of
 *     the receiver. The scale factor 0.5 makes the new image 50% of the size of the receiver.
 *
 * @overload scale!(cols, rows)
 *   @param cols [Numeric] The desired width.
 *   @param rows [Numeric] The desired height.
 *
 * @return [Magick::Image] self
 * @see Image#sample
 * @see Image#scale!
 */
VALUE
Image_scale_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return scale(True, argc, argv, self, GVL_FUNC(ScaleImage));
}


// aliases for common use of structure types; SampleImage, ScaleImage,
typedef GVL_STRUCT_TYPE(SampleImage) GVL_STRUCT_TYPE(scale);

/**
 * Call ScaleImage or SampleImage
 *
 * Notes:
 *   - If 1 argument > 0, multiply current size by this much.
 *   - If 2 arguments, (cols, rows).
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param scaler which scalar to use (ScaleImage or SampleImage)
 * @return self if bang, otherwise a new image
 * @see Image_sample
 * @see Image_sample_bang
 * @see Image_scale
 * @see Image_scale_bang
 */
static VALUE
scale(int bang, int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    unsigned long columns, rows;
    double scale_arg, drows, dcols;
    ExceptionInfo *exception;

    image = rm_image_get(self);

    switch (argc)
    {
        case 2:
            columns = NUM2ULONG(argv[0]);
            rows    = NUM2ULONG(argv[1]);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            if (columns == 0 || rows == 0)
            {
                rb_raise(rb_eArgError, "invalid result dimension (%lu, %lu given)", columns, rows);
            }
            break;
        case 1:
            scale_arg = NUM2DBL(argv[0]);
            if (scale_arg <= 0)
            {
                rb_raise(rb_eArgError, "invalid scale value (%g given)", scale_arg);
            }
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            drows = scale_arg * image->rows + 0.5;
            dcols = scale_arg * image->columns + 0.5;
            if (drows > (double)ULONG_MAX || dcols > (double)ULONG_MAX)
            {
                rb_raise(rb_eRangeError, "resized image too big");
            }
            rows = (unsigned long) drows;
            columns = (unsigned long) dcols;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL_FP(call, scale, fp, image, columns, rows, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}


/**
 * Return the scene number assigned to the image the last time the image was written to a
 * multi-image image file.
 *
 * @return [Integer] the image scene
 */
VALUE
Image_scene(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(scene, ulong);
}


/**
 * Selectively blur pixels within a contrast threshold.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow and memory hungry. For example, a sigma of 30 can take many
 * seconds on a 640x480 image. A very large sigma can make it try to allocate tens of gigabytes.
 * A radius of 1.0 or more sets the kernel size instead. A radius much smaller than sigma is
 * faster, but it cuts off the kernel and changes the result.
 *
 * @overload selective_blur_channel(radius, sigma, threshold, channel = Magick::AllChannels)
 *   @param radius [Numeric] the radius value
 *   @param sigma [Numeric] the sigma value. This value cannot be 0.0.
 *   @param threshold [Numeric, String] Either a number between 0.0 and 1.0 or a string in the form
 *     "NN%"
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload selective_blur_channel(radius, sigma, threshold, *channels)
 *   @param radius [Numeric] the radius value
 *   @param sigma [Numeric] the sigma value. This value cannot be 0.0.
 *   @param threshold [Numeric, String] Either a number between 0.0 and 1.0 or a string in the form
 *     "NN%"
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_selective_blur_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double radius, sigma, threshold;
    ExceptionInfo *exception;
    ChannelType channels;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 3)
    {
        raise_ChannelType_error(argv[argc-1]);
    }
    if (argc != 3)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 3 or more)", argc);
    }
    radius = NUM2DBL(argv[0]);
    sigma = NUM2DBL(argv[1]);

    // threshold is either a floating-point number or a string in the form "NN%".
    // Either way it's supposed to represent a percentage of the QuantumRange.
    threshold = rm_percentage(argv[2], 1.0) * QuantumRange;

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, SelectiveBlurImage, masked, radius, sigma, threshold, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, SelectiveBlurImageChannel, image, channels, radius, sigma, threshold, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Sets the depth of the image channel.
 *
 * @param channel_arg [Magick::ChannelType] the channel
 * @param depth [Numeric] the depth, between 1 and 64
 * @return self
 */
VALUE
Image_set_channel_depth(VALUE self, VALUE channel_arg, VALUE depth)
{
    Image *image;
    ChannelType channel;
    unsigned long channel_depth;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

    VALUE_TO_ENUM(channel_arg, channel, ChannelType);
    channel_depth = NUM2ULONG(depth);
    image = rm_check_frozen(self);

    // Some coders size a row from the depth. A depth of 0 (PPM) or far above
    // 64 (CIN) makes them access memory outside of the row.
    if (channel_depth < 1 || channel_depth > 64)
    {
        rb_raise(rb_eArgError, "depth must be between 1 and 64");
    }

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(image, channel);
    DECLARE_GVL_CALL(call, SetImageDepth, image, channel_depth, exception);
    call.update(self).restore_mask(image, channel_mask).release(exception).run<void>();
    END_CHANNEL_MASK(image);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SetImageChannelDepth, image, channel, channel_depth);
    call.update(self).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    return self;
}


/**
 * Constructs a grayscale image for each channel specified.
 *
 * @overload separate(channel = Magick::AllChannels)
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload separate(*channels)
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::ImageList] a new ImageList
 */
VALUE
Image_separate(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_images;
    ChannelType channels = UndefinedChannel;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // All arguments are ChannelType enums
    if (argc > 0)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, SeparateImages, masked, exception);
    new_images = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_images);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, SeparateImages, image, channels, exception);
    new_images = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_images, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_imagelist_from_images(new_images);
}


/**
 * Applies a special effect to the image, similar to the effect achieved in a photo darkroom by
 * sepia toning.
 *
 * @overload sepiatone(threshold = Magick::QuantumRange)
 *   @param threshold [Numeric] Threshold ranges from 0 to QuantumRange and is a measure of the extent
 *     of the sepia toning. A threshold of 80% is a good starting point for a reasonable tone.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_sepiatone(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double threshold = (double) QuantumRange;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 1:
            threshold = NUM2DBL(argv[0]);
            break;
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SepiaToneImage, image, threshold, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Segments an image by analyzing the histograms of the color components and identifying units that
 * are homogeneous with the fuzzy c-means technique.
 *
 * @overload segment(colorspace = Magick::RGBColorspace, cluster_threshold = 1.0, smoothing_threshold = 1.5, verbose = false)
 *   @param colorspace [Magick::ColorspaceType] A ColorspaceType value. Empirical evidence suggests
 *     that distances in YUV or YIQ correspond to perceptual color differences more closely than do
 *     distances in RGB space. The image is then returned to RGB colorspace after color reduction.
 *   @param cluster_threshold [Numeric] The number of pixels in each cluster must exceed the
 *     cluster threshold to be considered valid.
 *   @param smoothing_threshold [Numeric] The smoothing threshold eliminates noise in the second
 *     derivative of the histogram. As the value is increased, you can expect a smoother second
 *     derivative.
 *   @param verbose [Boolean] If true, segment prints detailed information about the identified classes.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_segment(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ColorspaceType colorspace   = RGBColorspace;    // These are the Magick++ defaults
    MagickBooleanType verbose   = MagickFalse;
    double cluster_threshold    = 1.0;
    double smoothing_threshold  = 1.5;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 4:
            verbose = (MagickBooleanType)RTEST(argv[3]);
        case 3:
            smoothing_threshold = NUM2DBL(argv[2]);
        case 2:
            cluster_threshold = NUM2DBL(argv[1]);
        case 1:
            VALUE_TO_ENUM(argv[0], colorspace, ColorspaceType);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 4)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SegmentImage, new_image, colorspace, verbose, cluster_threshold, smoothing_threshold, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SegmentImage, new_image, colorspace, verbose, cluster_threshold, smoothing_threshold);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


// GetImageProperty of ImageMagick 6 evaluates a stored "fx:" key, which an
// image file can carry, and may free the key when it stores the result.
static const char *
get_stored_property(const Image *image, const char *property)
{
    return (const char *)GetValueFromSplayTree((SplayTreeInfo *)image->properties, property);
}


/**
 * If called with an associated block, properties runs the block once for each property defined for
 * the image. The block arguments are the property name and its value. If there is no block,
 * properties returns a hash with one element for each property. The hash key is the property name
 * and the associated value is the property value.
 *
 * ImageMagick 6 evaluates a property name that begins with "fx:", regardless of case, as an
 * expression. With ImageMagick 6, RMagick removes such properties when it reads an image, and when
 * Image#[] gets a name that begins with "xmp:".
 *
 * @overload properties
 *   @return [Hash<String, String>] the properties
 *
 * @overload properties
 *   @yield [property, value]
 *   @yieldparam property [String] property key
 *   @yieldparam value [String] property value
 *   @return [Magick::Image] self
 */
VALUE
Image_properties(VALUE self)
{
    Image *image;
    VALUE attr_hash, ary;
    const char *property, *value;

    if (OBJ_FROZEN(self))
    {
        VALUE properties = read_copy(self, Image_properties);

        return rb_block_given_p() ? self : properties;
    }

    image = rm_check_readable(self);

    if (rb_block_given_p())
    {
        long i;

        // Collect the properties first so that the property iterator is not
        // held across rb_yield.
        ary = rb_ary_new();

        ResetImagePropertyIterator(image);
        property = GetNextImageProperty(image);
        while (property)
        {
            value = get_stored_property(image, property);
            rb_ary_push(ary, rb_assoc_new(rb_str_new2(property), value ? rb_str_new2(value) : Qnil));
            property = GetNextImageProperty(image);
        }

        for (i = 0; i < RARRAY_LEN(ary); i++)
        {
            rb_yield(rb_ary_entry(ary, i));
        }

        RB_GC_GUARD(ary);

        return self;
    }

    // otherwise return properties hash
    else
    {
        attr_hash = rb_hash_new();
        ResetImagePropertyIterator(image);
        property = GetNextImageProperty(image);
        while (property)
        {
            value = get_stored_property(image, property);
            rb_hash_aset(attr_hash, rb_str_new2(property), value ? rb_str_new2(value) : Qnil);
            property = GetNextImageProperty(image);
        }

        RB_GC_GUARD(attr_hash);

        return attr_hash;
    }

}


/**
 * Shine a distant light on an image to create a three-dimensional effect. You control the
 * positioning of the light with azimuth and elevation; azimuth is measured in degrees off the x
 * axis and elevation is measured in degrees above the image.
 *
 * @overload shade(shading = false, azimuth = 30.0, elevation = 30.0)
 *   @param shading [Boolean] If true, shade shades the intensity of each pixel.
 *   @param azimuth [Numeric] The light source direction. The azimuth is measured in degrees. 0 is at
 *     3 o'clock. Increasing values move the light source counter-clockwise.
 *   @param elevation [Numeric] The light source elevation, measured in degrees above the image. 90
 *     is directly above it.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_shade(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double azimuth = 30.0, elevation = 30.0;
    MagickBooleanType shading = MagickFalse;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 3:
            elevation = NUM2DBL(argv[2]);
        case 2:
            azimuth = NUM2DBL(argv[1]);
        case 1:
            shading = (MagickBooleanType)RTEST(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 3)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ShadeImage, image, shading, azimuth, elevation, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Call ShadowImage. X- and y-offsets are the pixel offset. Alpha is either a number between 0 and 1
 * or a string "NN%". Sigma is the std. dev. of the Gaussian, in pixels.
 *
 * @overload Image#shadow(x_offset = 4, y_offset = 4, sigma = 4.0, alpha = 1.0)
 *   @param x_offset [Numeric] The shadow x-offset
 *   @param y_offset [Numeric] The shadow y-offset
 *   @param sigma [Numeric] The standard deviation of the Gaussian operator used to produce the
 *     shadow. The higher the number, the "blurrier" the shadow, but the longer it takes to produce
 *     the shadow. Must be > 0.0.
 *   @param alpha [Numeric, String] The percent alpha of the shadow. The argument may be a
 *     floating-point numeric value or a string in the form "NN%".
 *   @return [Magick::Image] a new image
 */
VALUE
Image_shadow(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double alpha = 100.0;
    double sigma = 4.0;
    long x_offset = 4L;
    long y_offset = 4L;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 4:
            alpha = rm_percentage(argv[3], 1.0);   // Clamp to 1.0 < x <= 100.0
            if (fabs(alpha) < 0.01)
            {
                rb_warning("shadow will be transparent - alpha %g very small", alpha);
            }
            alpha = FMIN(alpha, 1.0);
            alpha = FMAX(alpha, 0.01);
            alpha *= 100.0;
        case 3:
            sigma = NUM2DBL(argv[2]);
        case 2:
            y_offset = NUM2LONG(argv[1]);
        case 1:
            x_offset = NUM2LONG(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 4)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ShadowImage, image, alpha, sigma, x_offset, y_offset, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Sharpen an image.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow. For example, a sigma of 30 can take a few seconds on a
 * 640x480 image. A radius of 1.0 or more sets the kernel size instead. A radius much smaller
 * than sigma is faster, but it cuts off the kernel and changes the result.
 *
 * @overload sharpen(radius = 0.0, sigma = 1.0)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_sharpen(int argc, VALUE *argv, VALUE self)
{
    return effect_image(self, argc, argv, GVL_FUNC(SharpenImage));
}


/**
 * Sharpen image on a channel.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow. For example, a sigma of 30 can take a few seconds on a
 * 640x480 image. A radius of 1.0 or more sets the kernel size instead. A radius much smaller
 * than sigma is faster, but it cuts off the kernel and changes the result.
 *
 * @overload sharpen_channel(radius = 0.0, sigma = 1.0, channel = Magick::AllChannels)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload sharpen_channel(radius = 0.0, sigma = 1.0, *channels)
 *   @param radius [Numeric] The radius of the Gaussian operator.
 *   @param sigma [Numeric] The sigma (standard deviation) of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_sharpen_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    ExceptionInfo *exception;
    double radius = 0.0, sigma = 1.0;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    // There must be 0, 1, or 2 remaining arguments.
    switch (argc)
    {
        case 2:
            sigma = NUM2DBL(argv[1]);
            /* Fall thru */
        case 1:
            radius = NUM2DBL(argv[0]);
            /* Fall thru */
        case 0:
            break;
        default:
            raise_ChannelType_error(argv[argc-1]);
    }

    check_sigma(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, SharpenImage, masked, radius, sigma, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, SharpenImageChannel, image, channels, radius, sigma, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif

    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Shave pixels from the image edges, leaving the center rectangle.
 *
 * @param width [Numeric] the number of pixels to remove from the left and right sides
 * @param height [Numeric] the number of pixels to remove from the top and bottom
 * @return [Magick::Image] a new image
 * @see Image#shave!
 */
VALUE
Image_shave(VALUE self, VALUE width, VALUE height)
{
    rm_check_readable(self);
    return xform_image(False, self, INT2FIX(0), INT2FIX(0), width, height, GVL_FUNC(ShaveImage));
}


/**
 * Shave pixels from the image edges, leaving the center rectangle.
 * In-place form of {Image#shave}.
 *
 * @param width [Numeric] the number of pixels to remove from the left and right sides
 * @param height [Numeric] the number of pixels to remove from the top and bottom
 * @return [Magick::Image] self
 * @see Image#shave
 */
VALUE
Image_shave_bang(VALUE self, VALUE width, VALUE height)
{
    rm_check_frozen(self);
    return xform_image(True, self, INT2FIX(0), INT2FIX(0), width, height, GVL_FUNC(ShaveImage));
}


/**
 * Shearing slides one edge of an image along the X or Y axis, creating a parallelogram. An X
 * direction shear slides an edge along the X axis, while a Y direction shear slides an edge along
 * the Y axis. The amount of the shear is controlled by a shear angle. For X direction shears,
 * x_shear is measured relative to the Y axis, and similarly, for Y direction shears y_shear is
 * measured relative to the X axis. Empty triangles left over from shearing the image are filled
 * with the background color.
 *
 * @param x_shear [Numeric] the x shear (in degrees)
 * @param y_shear [Numeric] the y shear (in degrees)
 * @return [Magick::Image] a new image
 */
VALUE
Image_shear(VALUE self, VALUE x_shear, VALUE y_shear)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    double x = NUM2DBL(x_shear);
    double y = NUM2DBL(y_shear);

    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ShearImage, image, x, y, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Adjusts the contrast of an image channel with a non-linear sigmoidal contrast
 * algorithm. Increases the contrast of the image using a sigmoidal transfer function without
 * saturating highlights or shadows.
 *
 * @overload sigmoidal_contrast_channel(contrast = 3.0, midpoint = 50.0, sharpen = false, channel = Magick::AllChannels)
 *   @param contrast [Numeric] indicates how much to increase the contrast
 *     (0 is none; 3 is typical; 20 is pushing it)
 *   @param midpoint [Numeric] indicates where midtones fall in the resultant image (0 is white; 50%
 *     is middle-gray; 100% is black). Note that "50%" means "50% of the quantum range." This argument
 *     is a number between 0 and QuantumRange. To specify "50%" use QuantumRange * 0.50.
 *   @param sharpen [Boolean] Set sharpen to true to increase the image contrast otherwise the
 *     contrast is reduced.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload sigmoidal_contrast_channel(contrast = 3.0, midpoint = 50.0, sharpen = false, *channels)
 *   @param contrast [Numeric] indicates how much to increase the contrast
 *     (0 is none; 3 is typical; 20 is pushing it)
 *   @param midpoint [Numeric] indicates where midtones fall in the resultant image (0 is white; 50%
 *     is middle-gray; 100% is black). Note that "50%" means "50% of the quantum range." This argument
 *     is a number between 0 and QuantumRange. To specify "50%" use QuantumRange * 0.50.
 *   @param sharpen [Boolean] Set sharpen to true to increase the image contrast otherwise the
 *     contrast is reduced.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_sigmoidal_contrast_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickBooleanType sharpen = MagickFalse;
    double contrast = 3.0;
    double midpoint = 50.0;
    ChannelType channels;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);

    switch (argc)
    {
        case 3:
            sharpen  = (MagickBooleanType) RTEST(argv[2]);
        case 2:
            midpoint = NUM2DBL(argv[1]);
        case 1:
            contrast = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            raise_ChannelType_error(argv[argc-1]);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    BEGIN_CHANNEL_MASK(new_image, channels);
    DECLARE_GVL_CALL(call, SigmoidalContrastImage, new_image, sharpen, contrast, midpoint, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    END_CHANNEL_MASK(new_image);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SigmoidalContrastImageChannel, new_image, channels, sharpen, contrast, midpoint);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


static rm_gvl_call &
mark_signature(rm_gvl_call &call, VALUE obj)
{
    return OBJ_FROZEN(obj) ? call.read(obj) : call.update(obj);
}

// SignatureImage stores the signature in a property of the image. A frozen
// image may be shared with other Ractors, so the signature of a frozen image is
// computed on a copy that shares its pixels.
static VALUE
image_signature(VALUE obj, VALUE other = Qnil)
{
    Image *image, *target;
    const char *signature;
    char digest[64];
    bool frozen = OBJ_FROZEN(obj);
    ExceptionInfo *exception;

    image = frozen ? rm_check_readable(obj) : rm_check_writable(obj);
    exception = AcquireExceptionInfo();
    target = frozen ? shallow_clone(image, exception) : image;

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, SignatureImage, target, exception);
#else
    if (frozen)
    {
        // CloneImage passes on what is left in the exception of the image.
        ClearMagickException(&target->exception);
    }
    DECLARE_GVL_CALL(call, SignatureImage, target);
#endif
    if (frozen)
    {
        call.destroy(target);
    }
    mark_signature(call, obj);
    if (!NIL_P(other))
    {
        mark_signature(call, other);
    }
    call.release(exception).run<void>();
#if defined(IMAGEMAGICK_7)
    rm_check_exception(exception, target, frozen ? DestroyOnError : RetainOnError);
    DestroyExceptionInfo(exception);
#else
    DestroyExceptionInfo(exception);
    rm_check_image_exception(target, frozen ? DestroyOnError : RetainOnError);
#endif

    signature = rm_get_property(target, "signature");
    if (signature)
    {
        memcpy(digest, signature, sizeof(digest));
    }
    if (frozen)
    {
        DestroyImage(target);
    }
    return signature ? rb_str_new(digest, sizeof(digest)) : Qnil;
}


/**
 * Compute a message digest from an image pixel stream with an implementation of the NIST SHA-256
 * Message Digest algorithm.
 *
 * @return [String, nil] the message digest
 */
VALUE
Image_signature(VALUE self)
{
    return image_signature(self);
}


/**
 * Simulates a pencil sketch. For best results start with a grayscale image.
 *
 * When radius is 0.0 or negative, ImageMagick picks a kernel size that grows with sigma, so a
 * large sigma makes this method slow. For example, a sigma of 100 can take many seconds on a
 * 640x480 image. A radius of 1.0 or more sets the kernel size instead. A radius much smaller
 * than sigma is faster, but it cuts off the kernel and changes the result.
 *
 * @overload sketch(radius = 0.0, sigma = 1.0, angle = 0.0)
 *   @param radius [Numeric] The radius
 *   @param sigma [Numeric] The standard deviation. This value cannot be 0.0.
 *   @param angle [Numeric] The angle (in degrees)
 *   @return [Magick::Image] a new image
 *   @see motion_blur
 */
VALUE
Image_sketch(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return motion_blur(argc, argv, self, GVL_FUNC(SketchImage));
}


/**
 * Apply a special effect to the image, similar to the effect achieved in a photo darkroom by
 * selectively exposing areas of photo sensitive paper to light. Threshold ranges from 0 to
 * QuantumRange and is a measure of the extent of the solarization.
 *
 * @overload solarize(threshold = 50.0)
 *   @param threshold [Numeric] Ranges from 0 to QuantumRange and is a measure of the extent of the
 *   solarization.
 *   @return a new image
 */
VALUE
Image_solarize(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double threshold = 50.0;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:
            threshold = NUM2DBL(argv[0]);
            if (threshold < 0.0 || threshold > QuantumRange)
            {
                rb_raise(rb_eArgError, "threshold out of range, must be >= 0.0 and < QuantumRange");
            }
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SolarizeImage, new_image, threshold, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SolarizeImage, new_image, threshold);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Compare two images.
 *
 * @param other [Object] other image
 * @return [-1, 0, 1, nil] the result of compare
 */
VALUE
Image_spaceship(VALUE self, VALUE other)
{
    VALUE sigA, sigB;
    int res;

    rm_check_readable(self);

    // If the other object isn't a Image object, then they can't be equal.
    if (!rb_obj_is_kind_of(other, Class_Image))
    {
        return Qnil;
    }

    rm_check_readable(other);

    sigA = image_signature(self, other);
    sigB = image_signature(other, self);
    if (NIL_P(sigA) || NIL_P(sigB))
    {
        rb_raise(Class_ImageMagickError, "can't get image signature");
    }

    res = memcmp(RSTRING_PTR(sigA), RSTRING_PTR(sigB), 64);
    res = res > 0 ? 1 : (res < 0 ? -1 :  0);    // reduce to 1, -1, 0

    RB_GC_GUARD(sigA);
    RB_GC_GUARD(sigB);

    return INT2FIX(res);
}


/**
 * Count the number of channels from the specified list are in an image. Note
 * that this method also removes invalid channels based on the image.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param channels the channels
 * @return number of channels
 */
static unsigned long
count_channels(Image *image, ChannelType *channels)
{
    unsigned long ncolors = 0UL;

    if (image->colorspace != CMYKColorspace)
    {
        *channels = (ChannelType) (*channels & ~IndexChannel);  /* remove index channels from count */
    }
#if defined(IMAGEMAGICK_7)
    if ( image->alpha_trait == UndefinedPixelTrait )
#else
    if ( image->matte == MagickFalse )
#endif
    {
        *channels = (ChannelType) (*channels & ~OpacityChannel);  /* remove matte/alpha *channels from count */
    }

    if (*channels & RedChannel)
    {
        ncolors += 1;
    }
    if (*channels & GreenChannel)
    {
        ncolors += 1;
    }
    if (*channels & BlueChannel)
    {
        ncolors += 1;
    }
    if (*channels & IndexChannel)
    {
        ncolors += 1;
    }
    if (*channels & OpacityChannel)
    {
        ncolors += 1;
    }

    return ncolors;
}


/**
 * Fills the image with the specified color or colors, starting at the x,y coordinates associated
 * with the color and using the specified interpolation method.
 *
 * @overload sparse_color(method, x1, y1, color)
 * @overload sparse_color(method, x1, y1, color, x2, y2, color)
 * @overload sparse_color(method, x1, y1, color, x2, y2, color, ...)
 * @overload sparse_color(method, x1, y1, color, channel)
 * @overload sparse_color(method, x1, y1, color, x2, y2, color, channel)
 * @overload sparse_color(method, x1, y1, color, x2, y2, color, ..., channel)
 * @overload sparse_color(method, x1, y1, color, channel, ...)
 * @overload sparse_color(method, x1, y1, color, x2, y2, color, channel, ...)
 * @overload sparse_color(method, x1, y1, color, x2, y2, color, ..., channel, ...)
 *   @param method [Magick::SparseColorMethod] the method
 *   @param x1 [Float] One or more x.
 *   @param y1 [Float] One or more y.
 *   @param color [Magick::Pixel, String] One or more color
 *   @param channel [Magick::ChannelType] one or more ChannelType arguments
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_sparse_color(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    unsigned long x, nargs, ncolors;
    SparseColorMethod method;
    int n, exp;
    double * volatile args;
    double *values;
    VALUE values_buf;
    ChannelType channels;
    MagickPixel pp;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    n = argc;
    channels = extract_channels(&argc, argv);
    n -= argc;  // n is now the number of channel arguments

    // After the channel arguments have been removed, and not counting the first
    // (method) argument, the number of arguments should be a multiple of 3.
    if (argc < 4 || argc % 3 != 1)
    {
        exp = (argc + 2) / 3 * 3;
        exp = max(exp, 3);
        rb_raise(rb_eArgError, "wrong number of arguments (expected at least %d, got %d)", n+exp+1,  n+argc);
    }

    // Get the method from the argument list
    VALUE_TO_ENUM(argv[0], method, SparseColorMethod);
    argv += 1;
    argc -= 1;

    // A lot of the following code is based on SparseColorOption, in wand/mogrify.c
    ncolors = count_channels(image, &channels);
    nargs = (argc / 3) * (2 + ncolors);

    // Convert the arguments into a buffer that GC frees if one of the
    // conversions below raises an exception.
    values = ALLOCV_N(double, values_buf, nargs);

    x = 0;
    n = 0;
    while (n < argc)
    {
        VALUE elem1 = argv[n++];
        VALUE elem2 = argv[n++];
        if (rm_check_num2dbl(elem1) && rm_check_num2dbl(elem2))
        {
            values[x++] = NUM2DBL(elem1);
            values[x++] = NUM2DBL(elem2);
        }
        else
        {
            rb_raise(rb_eTypeError, "type mismatch: %s and %s given", rb_class2name(CLASS_OF(elem1)), rb_class2name(CLASS_OF(elem2)));
        }
        image = color_to_magickpixel(self, &pp, argv[n++]);
        if (channels & RedChannel)
        {
            values[x++] = pp.red / QuantumRange;
        }
        if (channels & GreenChannel)
        {
            values[x++] = pp.green / QuantumRange;
        }
        if (channels & BlueChannel)
        {
            values[x++] = pp.blue / QuantumRange;
        }
        if (channels & IndexChannel)
        {
#if defined(IMAGEMAGICK_7)
            values[x++] = pp.black / QuantumRange;
#else
            values[x++] = pp.index / QuantumRange;
#endif
        }
        if (channels & OpacityChannel)
        {
#if defined(IMAGEMAGICK_7)
            values[x++] = pp.alpha / QuantumRange;
#else
            values[x++] = pp.opacity / QuantumRange;
#endif
        }
    }

    args = ALLOC_N(double, nargs);
    memcpy(args, values, nargs * sizeof(double));
    ALLOCV_END(values_buf);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE_RELEASING(masked, image, channels, ruby_xfree, args);
    DECLARE_GVL_CALL(call, SparseColorImage, masked, method, nargs, args, exception);
    new_image = call.read(self).destroy(masked).free_buffer(args).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, SparseColorImage, image, channels, method, nargs, args, exception);
    new_image = call.read(self).free_buffer(args).release(exception).run<Image *>();
#endif
    xfree((void *) args);
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Splice a solid color into the part of the image specified by the x, y, width,
 * and height arguments. If the color argument is specified it must be a color
 * name or Pixel.
 *
 * @overload splice(x, y, width, height, color = self.background_color)
 *   @param x [Numeric] Describe the rectangle to be spliced.
 *   @param y [Numeric] Describe the rectangle to be spliced.
 *   @param width [Numeric] Describe the rectangle to be spliced.
 *   @param height [Numeric] Describe the rectangle to be spliced.
 *   @param color [Magick::Pixel, String] The color to be spliced.
 *   @return [Magick::Image] a new image
 *   @see Image#chop
 */
VALUE
Image_splice(int argc, VALUE *argv, VALUE self)
{
    Image *image, *clone, *new_image;
    PixelColor color;
    RectangleInfo rectangle;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 4:
            // use background color
            color = image->background_color;
            break;
        case 5:
            // Convert color argument to PixelColor
            Color_to_PixelColor(&color, argv[4]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 4 or 5)", argc);
            break;
    }

    rectangle.x      = NUM2LONG(argv[0]);
    rectangle.y      = NUM2LONG(argv[1]);
    rectangle.width  = NUM2ULONG(argv[2]);
    rectangle.height = NUM2ULONG(argv[3]);
    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    clone = shallow_clone(image, exception);
    clone->background_color = color;
    DECLARE_GVL_CALL(call, SpliceImage, clone, &rectangle, exception);
    new_image = call.read(self).destroy(clone).release(exception).run<Image *>();
    DestroyImage(clone);

    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Randomly displace each pixel in a block defined by "radius".
 *
 * @overload spread(radius = 3.0)
 *   @param radius [Numeric] The radius
 *   @return [Magick::Image] a new image
 */
VALUE
Image_spread(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double radius = 3.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 1:
            radius = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 or 1)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, SpreadImage, image, image->interpolate, radius, exception);
#else
    DECLARE_GVL_CALL(call, SpreadImage, image, radius, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Get the Boolean value that indicates the first image in an animation.
 *
 * @return [Boolean] true or false
 */
VALUE
Image_start_loop(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(start_loop, boolean);
}

/**
 * Set the Boolean value that indicates the first image in an animation.
 *
 * @param val [Boolean] true or false
 * @return [Boolean] the given value
 */
VALUE
Image_start_loop_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(start_loop, boolean);
}


/**
 * Hides a digital watermark in the receiver. You can retrieve the watermark by reading the file
 * with the stegano: prefix, thereby proving the authenticity of the file.
 *
 * The watermarked image must be saved in a lossless RGB format such as MIFF, or PNG. You cannot
 * save a watermarked image in a lossy format such as JPEG or a pseudocolor format such as GIF. Once
 * written, the file must not be modified or processed in any way.
 *
 * @param watermark_image [Magick::Image, Magick::ImageList] Either an imagelist or an image
 * @param offset [Numeric] the start position within the image to hide the watermark.
 * @return [Magick::Image] a new image
 */
VALUE
Image_stegano(VALUE self, VALUE watermark_image, VALUE offset)
{
    Image *image, *clone, *new_image;
    VALUE wm_image;
    Image *watermark;
    ssize_t pixel_offset;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    wm_image = rm_cur_image(watermark_image);
    watermark = rm_check_readable(wm_image);

    pixel_offset = NUM2LONG(offset);
    image = rm_check_readable(self);
    watermark = rm_check_readable(wm_image);

    exception = AcquireExceptionInfo();
    clone = shallow_clone(image, exception);
    clone->offset = pixel_offset;
    DECLARE_GVL_CALL(call, SteganoImage, clone, watermark, exception);
    new_image = call.read(self).read(wm_image).destroy(clone).release(exception).run<Image *>();
    DestroyImage(clone);
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(wm_image);

    return rm_image_new(new_image);
}


/**
 * Combine two images and produces a single image that is the composite of a left and right image of
 * a stereo pair. Special red-green stereo glasses are required to view this effect.
 *
 * @param offset_image_arg [Magick::Image, Magick::ImageList] Either an imagelist or an image.
 * @return [Magick::Image] a new image
 */
VALUE
Image_stereo(VALUE self, VALUE offset_image_arg)
{
    Image *image, *new_image;
    VALUE offset_image;
    Image *offset;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    offset_image = rm_cur_image(offset_image_arg);
    offset = rm_check_readable(offset_image);
    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, StereoImage, image, offset, exception);
    new_image = call.read(self).read(offset_image).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);

    DestroyExceptionInfo(exception);

    RB_GC_GUARD(offset_image);

    return rm_image_new(new_image);
}


/**
 * Return the image's storage class (a.k.a. storage type, class type). If DirectClass then the
 * pixels contain valid RGB or CMYK colors.  If PseudoClass then the image has a colormap referenced
 * by the pixel's index member.
 *
 * @return [Magick::ClassType] the storage class
 */
VALUE
Image_class_type(VALUE self)
{
    Image *image = rm_check_readable(self);
    return ClassType_find(image->storage_class);
}


/**
 * Change the image's storage class.
 *
 * @param new_class_type [Magick::ClassType] the storage class
 * @return [Magick::ClassType] the given value
 */
VALUE
Image_class_type_eq(VALUE self, VALUE new_class_type)
{
    Image *image;
    ClassType class_type;
    QuantizeInfo qinfo;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);

    VALUE_TO_ENUM(new_class_type, class_type, ClassType);

    if (class_type == UndefinedClass)
    {
        rb_raise(rb_eArgError, "Invalid class type specified.");
    }

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
#endif

    if (image->storage_class == PseudoClass && class_type == DirectClass)
    {
#if defined(IMAGEMAGICK_7)
        DECLARE_GVL_CALL(call, SyncImage, image, exception);
        call.update(self).release(exception).run<void>();
        CHECK_EXCEPTION();
#else
        DECLARE_GVL_CALL(call, SyncImage, image);
        call.update(self).run<void>();
        rm_check_image_exception(image, RetainOnError);
#endif
        magick_free(image->colormap);
        image->colormap = NULL;
    }
    else if (image->storage_class == DirectClass && class_type == PseudoClass)
    {
        GetQuantizeInfo(&qinfo);
        qinfo.number_colors = QuantumRange+1;
#if defined(IMAGEMAGICK_7)
        DECLARE_GVL_CALL(call, QuantizeImage, &qinfo, image, exception);
        call.update(self).release(exception).run<void>();
        CHECK_EXCEPTION();
#else
        DECLARE_GVL_CALL(call, QuantizeImage, &qinfo, image);
        call.update(self).run<void>();
        rm_check_image_exception(image, RetainOnError);
#endif
    }

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, SetImageStorageClass, image, class_type, exception);
    call.update(self).release(exception).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, SetImageStorageClass, image, class_type);
    call.update(self).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif
    return new_class_type;
}


/**
 * Replace the pixels in the specified rectangle with the pixels in the pixels array.
 *
 * - This is the complement of get_pixels. The array object returned by get_pixels is suitable for
 *   use as the "new_pixels" argument.
 *
 * @param x_arg [Numeric] x position of start of region
 * @param y_arg [Numeric] y position of start of region
 * @param cols_arg [Numeric] width of region
 * @param rows_arg [Numeric] height of region
 * @param new_pixels [Array<Magick::Pixel>] the replacing pixels
 * @return [Magick::Image] self
 */
VALUE
Image_store_pixels(VALUE self, VALUE x_arg, VALUE y_arg, VALUE cols_arg,
                   VALUE rows_arg, VALUE new_pixels)
{
    Image *image;
    Pixel *pixel;
    VALUE new_pixel;
    long n, size;
    long x, y, cols, rows;
    MagickBooleanType okay;
    ExceptionInfo *exception;
#if defined(IMAGEMAGICK_7)
    Quantum *pixels;
#else
    PixelPacket *pixels;
#endif

    image = rm_check_frozen(self);

    x = NUM2LONG(x_arg);
    y = NUM2LONG(y_arg);
    cols = NUM2LONG(cols_arg);
    rows = NUM2LONG(rows_arg);
    image = rm_check_frozen(self);
    check_pixel_geometry(image, x, y, cols, rows);

    size = cols * rows;
    new_pixels = rb_Array(new_pixels);
    rm_check_ary_len(new_pixels, size);
    image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, SetImageStorageClass, image, DirectClass, exception);
    okay = call.update(self).release(exception).run<MagickBooleanType>();
    CHECK_EXCEPTION();
    if (!okay)
    {
        DestroyExceptionInfo(exception);
        rb_raise(Class_ImageMagickError, "SetImageStorageClass failed. Can't store pixels.");
    }
#else
    DECLARE_GVL_CALL(call, SetImageStorageClass, image, DirectClass);
    okay = call.update(self).run<MagickBooleanType>();
    rm_check_image_exception(image, RetainOnError);
    if (!okay)
    {
        rb_raise(Class_ImageMagickError, "SetImageStorageClass failed. Can't store pixels.");
    }
    exception = AcquireExceptionInfo();
#endif

    // Get a pointer to the pixels. Replace the values with the PixelPackets
    // from the pixels argument.
    {
        CacheView *view = AcquireAuthenticCacheView(image, exception);
        DECLARE_GVL_CALL(call, GetCacheViewAuthenticPixels, view, x, y, (size_t)cols, (size_t)rows, exception);
        pixels = call.update(self).cleanup(destroy_cache_view, view).release(exception).run<decltype(pixels)>();
        check_cache_view_exception(view, exception);

        if (pixels)
        {
#if defined(IMAGEMAGICK_6)
            IndexPacket *indexes = GetCacheViewAuthenticIndexQueue(view);
#endif
            for (n = 0; n < size; n++)
            {
                new_pixel = rb_ary_entry(new_pixels, n);
                if (!rb_typeddata_is_kind_of(new_pixel, &rm_pixel_data_type))
                {
                    DestroyCacheView(view);
                    DestroyExceptionInfo(exception);
                    rb_raise(rb_eTypeError, "Item in array should be a Pixel.");
                }
                TypedData_Get_Struct(new_pixel, Pixel, &rm_pixel_data_type, pixel);
#if defined(IMAGEMAGICK_7)
                SetPixelRed(image,   pixel->red,   pixels);
                SetPixelGreen(image, pixel->green, pixels);
                SetPixelBlue(image,  pixel->blue,  pixels);
                SetPixelAlpha(image, pixel->alpha, pixels);
                SetPixelBlack(image, pixel->black, pixels);
                pixels += GetPixelChannels(image);
#else
                SetPixelRed(pixels, pixel->red);
                SetPixelGreen(pixels, pixel->green);
                SetPixelBlue(pixels, pixel->blue);
                SetPixelOpacity(pixels, pixel->opacity);
                if (indexes)
                {
                    SetPixelIndex(indexes + n, pixel->black);
                }
                pixels++;
#endif
            }
            DECLARE_GVL_CALL(sync_call, SyncCacheViewAuthenticPixels, view, exception);
            sync_call.update(self).cleanup(destroy_cache_view, view).release(exception).run<void>();
            check_cache_view_exception(view, exception);
        }

        DestroyCacheView(view);
        DestroyExceptionInfo(exception);
    }

    RB_GC_GUARD(new_pixel);

    return self;
}


/**
 * Strips an image of all profiles and comments.
 *
 * @return [Magick::Image] self
 */
VALUE
Image_strip_bang(VALUE self)
{
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    Image *image = rm_check_frozen(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    StripImage(image, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    StripImage(image);
    rm_check_image_exception(image, RetainOnError);
#endif
    return self;
}


/**
 * Swirl the pixels about the center of the image, where degrees indicates the sweep of the arc
 * through which each pixel is moved. You get a more dramatic effect as the degrees move from 1 to
 * 360.
 *
 * @param degrees_obj [Numeric] the degrees
 * @return [Magick::Image] a new image
 */
VALUE
Image_swirl(VALUE self, VALUE degrees_obj)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    double degrees = NUM2DBL(degrees_obj);

    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, SwirlImage, image, degrees, image->interpolate, exception);
#else
    DECLARE_GVL_CALL(call, SwirlImage, image, degrees, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Emulates Magick++'s floodFillTexture.
 *
 * If the FloodfillMethod method is specified, flood-fills texture across pixels starting at the
 * target pixel and matching the specified color.
 *
 * If the FillToBorderMethod method is specified, flood-fills 'texture across pixels starting at the
 * target pixel and stopping at pixels matching the specified color.'
 *
 * @param color_obj [Magick::Pixel, String] the color
 * @param texture_obj [Magick::Image, Magick::ImageList] the texture to fill
 * @param x_obj [Numeric] the x position
 * @param y_obj [Numeric] the y position
 * @param method_obj [Magick::PaintMethod] the method to call (FloodfillMethod or FillToBorderMethod)
 * @return [Magick::Image] a new image
 */
VALUE
Image_texture_flood_fill(VALUE self, VALUE color_obj, VALUE texture_obj,
                         VALUE x_obj, VALUE y_obj, VALUE method_obj)
{
    Image *image, *new_image;
    Image *texture_image, *pattern;
    Pixel color;
    VALUE texture, new_obj;
    DrawInfo *draw_info;
    long x, y;
    PaintMethod method;
    MagickPixel color_mpp;
    MagickBooleanType invert;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

    color_to_image_pixel(image->colorspace, &color, color_obj);
    texture = rm_cur_image(texture_obj);
    texture_image = rm_check_readable(texture);

    x = NUM2LONG(x_obj);
    y = NUM2LONG(y_obj);
    image = rm_check_readable(self);
    texture_image = rm_check_readable(texture);

    if ((unsigned long)x > image->columns || (unsigned long)y > image->rows)
    {
        rb_raise(rb_eArgError, "target out of range. %ldx%ld given, image is %" RMIuSIZE "x%" RMIuSIZE "",
                 x, y, image->columns, image->rows);
    }

    VALUE_TO_ENUM(method_obj, method, PaintMethod);
    if (method != FillToBorderMethod && method != FloodfillMethod)
    {
        rb_raise(rb_eArgError, "paint method must be FloodfillMethod or "
                 "FillToBorderMethod (%d given)", (int)method);
    }
    if (method == FillToBorderMethod)
    {
        invert = MagickTrue;
        border_color_to_colorspace(image, &color, image->colorspace);
    }
    else
    {
        invert = MagickFalse;
    }

    new_image = rm_clone_image(image, self, texture);
    new_obj = rm_image_wrap(new_image);

    // A frozen texture may be shared with other Ractors, whose calls would read
    // its pixel cache through the default nexus at once.
    pattern = OBJ_FROZEN(texture) ? rm_copy_image(texture_image, texture) : rm_clone_image(texture_image, texture);
    draw_info = CloneDrawInfo(NULL, NULL);
    if (!draw_info)
    {
        DestroyImage(pattern);
        rb_raise(rb_eNoMemError, "not enough memory to continue");
    }

    draw_info->fill_pattern = pattern;

    rm_init_magickpixel(new_image, &color_mpp);
    color_mpp.red   = (MagickRealType) color.red;
    color_mpp.green = (MagickRealType) color.green;
    color_mpp.blue  = (MagickRealType) color.blue;
#if defined(IMAGEMAGICK_7)
    color_mpp.black = (MagickRealType) color.black;
#else
    color_mpp.index = (MagickRealType) color.black;
#endif

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, FloodfillPaintImage, new_image, draw_info, &color_mpp, x, y, invert, exception);
    call.read(self).read(texture).release(draw_info).release(exception).run<void>();
    DestroyDrawInfo(draw_info);
    rm_check_exception(exception, new_image, RetainOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, FloodfillPaintImage, new_image, DefaultChannels, draw_info, &color_mpp, x, y, invert);
    call.read(self).read(texture).release(draw_info).run<void>();

    DestroyDrawInfo(draw_info);
    rm_check_image_exception(new_image, RetainOnError);
#endif

    rm_image_set(new_obj, new_image);

    RB_GC_GUARD(texture);
    RB_GC_GUARD(new_obj);

    return new_obj;
}


/**
 * Change the value of individual pixels based on the intensity of each pixel compared to
 * threshold. The result is a high-contrast, two color image.
 *
 * @param threshold_obj [Numeric] the threshold
 * @return [Magick::Image] a new image
 */
VALUE
Image_threshold(VALUE self, VALUE threshold_obj)
{
    Image *image, *new_image;
    double threshold = NUM2DBL(threshold_obj);
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, BilevelImage, new_image, threshold, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, BilevelImageChannel, new_image, DefaultChannels, threshold);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


// aliases for common use of structure types; WhiteThresholdImage
typedef GVL_STRUCT_TYPE(WhiteThresholdImage) GVL_STRUCT_TYPE(threshold_image);

/**
 * Call one of the xxxxThresholdImage methods.
 *
 * No Ruby usage (internal function)
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @param thresholder which xxxxThresholdImage method to call
 * @return a new image
 */
static VALUE
threshold_image(int argc, VALUE *argv, VALUE self, gvl_function_t fp)
{
    Image *image, *new_image;
    double red, green, blue, alpha;
    char ctarg[200];
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
    VALUE red_obj, green_obj, blue_obj, kwargs;

    image = rm_check_readable(self);

    rb_scan_args(argc, argv, "12:", &red_obj, &green_obj, &blue_obj, &kwargs);
    switch (argc)
    {
        case 4:
            red     = NUM2DBL(red_obj);
            green   = NUM2DBL(green_obj);
            blue    = NUM2DBL(blue_obj);
            alpha   = get_named_alpha_value(kwargs);
            snprintf(ctarg, sizeof(ctarg), "%f,%f,%f,%f", red, green, blue, QuantumRange - alpha);
            break;
        case 3:
            red     = NUM2DBL(red_obj);
            green   = NUM2DBL(green_obj);
            blue    = NUM2DBL(blue_obj);
            snprintf(ctarg, sizeof(ctarg), "%f,%f,%f", red, green, blue);
            break;
        case 2:
            red     = NUM2DBL(red_obj);
            green   = NUM2DBL(green_obj);
            snprintf(ctarg, sizeof(ctarg), "%f,%f", red, green);
            break;
        case 1:
            red     = NUM2DBL(red_obj);
            snprintf(ctarg, sizeof(ctarg), "%f", red);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 4)", argc);
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL_FP(call, threshold_image, fp, new_image, ctarg, exception);
    call.read(self).destroy(new_image).release(exception).run<void>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL_FP(call, threshold_image, fp, new_image, ctarg);
    call.read(self).destroy(new_image).run<void>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif

    return rm_image_new(new_image);
}


/**
 * Fast resize for thumbnail images.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Uses BoxFilter, blur attribute of input image
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_thumbnail
 * @see Image_thumbnail_bang
 */
static VALUE
thumbnail(int bang, int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    unsigned long columns, rows;
    double scale_arg, drows, dcols;
    char image_geometry[MaxTextExtent];
    RectangleInfo geometry;
    ExceptionInfo *exception;

    image = rm_image_get(self);

    switch (argc)
    {
        case 2:
            columns = NUM2ULONG(argv[0]);
            rows = NUM2ULONG(argv[1]);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            if (columns == 0 || rows == 0)
            {
                rb_raise(rb_eArgError, "invalid result dimension (%lu, %lu given)", columns, rows);
            }
            break;
        case 1:
            scale_arg = NUM2DBL(argv[0]);
            if (scale_arg < 0.0)
            {
                rb_raise(rb_eArgError, "invalid scale value (%g given)", scale_arg);
            }
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);
            drows = scale_arg * image->rows + 0.5;
            dcols = scale_arg * image->columns + 0.5;
            if (drows > (double)ULONG_MAX || dcols > (double)ULONG_MAX)
            {
                rb_raise(rb_eRangeError, "resized image too big");
            }
            rows = (unsigned long) drows;
            columns = (unsigned long) dcols;
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 or 2)", argc);
            break;
    }

    snprintf(image_geometry, sizeof(image_geometry), "%lux%lu", columns, rows);

    exception = AcquireExceptionInfo();
    ParseRegionGeometry(image, image_geometry, &geometry, exception);
    rm_check_exception(exception, image, RetainOnError);

    DECLARE_GVL_CALL(call, ThumbnailImage, image, geometry.width, geometry.height, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
    rm_ensure_result(new_image);

    // The path of the source file. A PNG or MIFF file would reveal it.
    DeleteImageProperty(new_image, "Thumb::URI");

    if (bang)
    {
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}


/**
 * The thumbnail method is a fast resizing method suitable for use when the size of the resulting
 * image is < 10% of the original.
 *
 * @overload thumbnail(scale)
 *   @param scale [Numeric] The desired size represented as a floating-point number. For example, to
 *     make a thumbnail that is 9.5% of the size of the original image, use 0.095.
 *
 * @overload thumbnail(cols, rows)
 *   @param cols [Numeric] The desired width in pixels.
 *   @param rows [Numeric] The desired height.
 *
 * @return [Magick::Image] a new image
 * @see Image#thumbnail!
 */
VALUE
Image_thumbnail(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return thumbnail(False, argc, argv, self);
}


/**
 * The thumbnail method is a fast resizing method suitable for use when the size of the resulting
 * image is < 10% of the original.  In-place form of {Image#thumbnail}.
 *
 * @overload thumbnail!(scale)
 *   @param scale [Numeric] The desired size represented as a floating-point number. For example, to
 *     make a thumbnail that is 9.5% of the size of the original image, use 0.095.
 *
 * @overload thumbnail!(cols, rows)
 *   @param cols [Numeric] The desired width in pixels.
 *   @param rows [Numeric] The desired height.
 *
 * @return [Magick::Image] self
 * @see Image#thumbnail
 */
VALUE
Image_thumbnail_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return thumbnail(True, argc, argv, self);
}


/**
 * Get the number of ticks per second.
 * This attribute is used in conjunction with the delay attribute to establish the amount of time
 * that must elapse between frames in an animation.The default is 100.
 *
 * @return [Integer] ticks per second
 */
VALUE
Image_ticks_per_second(VALUE self)
{
    Image *image = rm_check_readable(self);
    return INT2FIX(image->ticks_per_second);
}


/**
 * Set the number of ticks per second.
 * This attribute is used in conjunction with the delay attribute to establish the amount of time
 * that must elapse between frames in an animation.The default is 100.
 *
 * @param tps [Numeric] ticks per second
 * @return [Numeric] the given value
 */
VALUE
Image_ticks_per_second_eq(VALUE self, VALUE tps)
{
    rm_check_frozen(self);
    unsigned long ticks_per_second = NUM2ULONG(tps);
    Image *image = rm_check_frozen(self);
    image->ticks_per_second = ticks_per_second;
    return tps;
}


/**
 * Applies a color vector to each pixel in the image.
 *
 * - Alpha values are percentages: 0.10 -> 10%.
 *
 * @overload tint(tint, red_alpha, green_alpha = red_alpha, blue_alpha = red_alpha, alpha_alpha = 1.0)
 *   @param tint [Magick::Pixel, String] the color name
 *   @param red_alpha [Numeric] the red value
 *   @param green_alpha [Numeric] the green value
 *   @param blue_alpha [Numeric] the blue value
 *   @param alpha_alpha [Numeric] accepted but ignored: TintImage leaves the alpha channel unchanged
 *   @return [Magick::Image] a new image
 */
VALUE
Image_tint(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    PixelColor tint;
    double red_pct_opaque, green_pct_opaque, blue_pct_opaque;
    double alpha_pct_opaque = 1.0;
    char alpha[50];
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    switch (argc)
    {
        case 2:
            red_pct_opaque   = NUM2DBL(argv[1]);
            green_pct_opaque = blue_pct_opaque = red_pct_opaque;
            break;
        case 3:
            red_pct_opaque   = NUM2DBL(argv[1]);
            green_pct_opaque = NUM2DBL(argv[2]);
            blue_pct_opaque  = red_pct_opaque;
            break;
        case 4:
            red_pct_opaque     = NUM2DBL(argv[1]);
            green_pct_opaque   = NUM2DBL(argv[2]);
            blue_pct_opaque    = NUM2DBL(argv[3]);
            break;
        case 5:
            red_pct_opaque     = NUM2DBL(argv[1]);
            green_pct_opaque   = NUM2DBL(argv[2]);
            blue_pct_opaque    = NUM2DBL(argv[3]);
            alpha_pct_opaque   = NUM2DBL(argv[4]);
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 2 to 5)", argc);
            break;
    }

    if (red_pct_opaque < 0.0 || green_pct_opaque < 0.0
        || blue_pct_opaque < 0.0 || alpha_pct_opaque < 0.0)
    {
        rb_raise(rb_eArgError, "alpha percentages must be non-negative.");
    }

    snprintf(alpha, sizeof(alpha),
            "%g,%g,%g,%g", red_pct_opaque*100.0, green_pct_opaque*100.0,
            blue_pct_opaque*100.0, alpha_pct_opaque*100.0);

    Color_to_PixelColor(&tint, argv[0]);
    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, TintImage, image, alpha, &tint, exception);
#else
    DECLARE_GVL_CALL(call, TintImage, image, alpha, tint, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Return a "blob" (a String) from the image.
 *
 * - The magick member of the Image structure determines the format of the
 *   returned blob (GIF, JPEG,  PNG, etc.)
 *
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [String] the blob
 * @see Image#from_blob
 */
VALUE
Image_to_blob(VALUE self)
{
    Image *image;
    Info *info;
    const MagickInfo *magick_info;
    VALUE info_obj;
    VALUE blob_str;
    void *blob = NULL;
    size_t length = 2048;       // Do what Magick++ does
    ExceptionInfo *exception;

    if (OBJ_FROZEN(self))
    {
        return write_copy(self, Image_to_blob);
    }

    // The user can specify the depth (8 or 16, if the format supports
    // both) and the image format by setting the depth and format
    // values in the info parm block.
    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    image = rm_check_frozen(self);

    exception = AcquireExceptionInfo();

    // Copy the depth and magick fields to the Image
    if (info->depth != 0)
    {
#if defined(IMAGEMAGICK_7)
        DECLARE_GVL_CALL(depth_call, SetImageDepth, image, info->depth, exception);
        depth_call.update(self).release(exception).run<void>();
        CHECK_EXCEPTION();
#else
        DECLARE_GVL_CALL(depth_call, SetImageDepth, image, info->depth);
        depth_call.update(self).release(exception).run<void>();
        rm_check_image_exception(image, RetainOnError);
#endif
    }

    if (*info->magick)
    {
        SetImageInfo(info, MagickTrue, exception);
        CHECK_EXCEPTION();

        if (*info->magick == '\0')
        {
            DestroyExceptionInfo(exception);
            return Qnil;
        }
        strlcpy(image->magick, info->magick, sizeof(image->magick));
    }

    // Fix #2844 - libjpeg exits when image is 0x0
    magick_info = GetMagickInfo(image->magick, exception);
    CHECK_EXCEPTION();

    if (magick_info)
    {
        if (  (!rm_strcasecmp(magick_info->name, "JPEG")
               || !rm_strcasecmp(magick_info->name, "JPG"))
              && (image->rows == 0 || image->columns == 0))
        {
            DestroyExceptionInfo(exception);
            rb_raise(rb_eRuntimeError, "Can't convert %" RMIuSIZE "x%" RMIuSIZE " %.4s image to a blob",
                     image->columns, image->rows, magick_info->name);
        }
    }

    DestroyExceptionInfo(exception);
    rm_sync_image_options(image, info, self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, ImageToBlob, info, image, &length, exception);
    blob = call.update(self).read(info_obj).free_result().release(exception).run<void *>();
    if (blob && exception->severity >= ErrorException)
    {
        magick_free((void*)blob);
        blob = NULL;
        length = 0;
    }
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    if (length == 0 || !blob)
    {
        return Qnil;
    }

    blob_str = rb_str_new((const char *)blob, length);

    magick_free((void*)blob);

    RB_GC_GUARD(info_obj);
    RB_GC_GUARD(blob_str);

    return blob_str;
}


/**
 * Convert a parsed color to another colorspace in the same way as converting an
 * image.
 *
 * No Ruby usage (internal function)
 *
 * @param parsed the parsed color
 * @param colorspace the colorspace to convert to
 * @param converted the MagickPixel to store the converted color in
 */
static void
transform_color(const PixelColor *parsed, ColorspaceType colorspace, MagickPixel *converted)
{
    Info *info;
    Image *image;
    ExceptionInfo *exception;

    info = CloneImageInfo(NULL);
    image = rm_acquire_image(info);
    DestroyImageInfo(info);

    if (!image)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue.");
    }

    image->background_color = *parsed;

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    SetImageExtent(image, 1, 1, exception);
    rm_check_exception(exception, image, DestroyOnError);
    SetImageColorspace(image, parsed->colorspace, exception);
    rm_check_exception(exception, image, DestroyOnError);
    SetImageBackgroundColor(image, exception);
    rm_check_exception(exception, image, DestroyOnError);
    TransformImageColorspace(image, colorspace, exception);
    rm_check_exception(exception, image, DestroyOnError);
    GetOneVirtualPixelInfo(image, UndefinedVirtualPixelMethod, 0, 0, converted, exception);
#else
    SetImageExtent(image, 1, 1);
    rm_check_image_exception(image, DestroyOnError);
    SetImageBackgroundColor(image);
    rm_check_image_exception(image, DestroyOnError);
    TransformImageColorspace(image, colorspace);
    rm_check_image_exception(image, DestroyOnError);
    exception = AcquireExceptionInfo();
    GetOneVirtualMagickPixel(image, 0, 0, converted, exception);
#endif
    rm_check_exception(exception, image, DestroyOnError);

    DestroyExceptionInfo(exception);
    DestroyImage(image);
}


#if defined(IMAGEMAGICK_6)
/**
 * Convert the CMYK channel values of a Pixel to RGB in the same way as converting
 * an image.
 *
 * No Ruby usage (internal function)
 *
 * @param pixel the Pixel with the CMYK channel values
 * @param rgb the PixelColor to store the RGB color in
 */
static void
cmyk_pixel_to_rgb(const Pixel *pixel, PixelColor *rgb)
{
    Info *info;
    Image *image;
    PixelPacket *q;

    info = CloneImageInfo(NULL);
    image = rm_acquire_image(info);
    DestroyImageInfo(info);

    if (!image)
    {
        rb_raise(rb_eNoMemError, "not enough memory to continue.");
    }

    SetImageExtent(image, 1, 1);
    rm_check_image_exception(image, DestroyOnError);
    SetImageColorspace(image, CMYKColorspace);
    rm_check_image_exception(image, DestroyOnError);
    q = QueueAuthenticPixels(image, 0, 0, 1, 1, &image->exception);
    rm_check_image_exception(image, DestroyOnError);
    if (!q)
    {
        DestroyImage(image);
        rb_raise(rb_eNoMemError, "not enough memory to continue.");
    }
    SetPixelRed(q, pixel->red);
    SetPixelGreen(q, pixel->green);
    SetPixelBlue(q, pixel->blue);
    SetPixelIndex(GetAuthenticIndexQueue(image), pixel->black);
    SyncAuthenticPixels(image, &image->exception);
    rm_check_image_exception(image, DestroyOnError);
    TransformImageColorspace(image, sRGBColorspace);
    rm_check_image_exception(image, DestroyOnError);
    GetOneVirtualPixel(image, 0, 0, rgb, &image->exception);
    rm_check_image_exception(image, DestroyOnError);
    rgb->opacity = pixel->opacity;

    DestroyImage(image);
}
#endif


/**
 * Convert a parsed color to CMYK for a CMYK image, and a CMYK color to sRGB for
 * other images.
 *
 * No Ruby usage (internal function)
 *
 * @param color the Pixel to modify
 * @param parsed the parsed color
 * @param colorspace the colorspace of the image
 */
static void
pixelcolor_to_colorspace(Pixel *color, const PixelColor *parsed, ColorspaceType colorspace)
{
    MagickPixel converted;

#if defined(IMAGEMAGICK_7)
    color->red   = parsed->red;
    color->green = parsed->green;
    color->blue  = parsed->blue;
    color->alpha = parsed->alpha;
    color->black = parsed->black;
    if ((parsed->colorspace == CMYKColorspace) != (colorspace == CMYKColorspace))
    {
        transform_color(parsed, colorspace == CMYKColorspace ? CMYKColorspace : sRGBColorspace, &converted);
        color->red   = converted.red;
        color->green = converted.green;
        color->blue  = converted.blue;
        color->black = converted.black;
    }
#else
    color->red     = parsed->red;
    color->green   = parsed->green;
    color->blue    = parsed->blue;
    color->opacity = parsed->opacity;
    color->black   = 0;
    if (colorspace == CMYKColorspace)
    {
        transform_color(parsed, CMYKColorspace, &converted);
        color->red   = converted.red;
        color->green = converted.green;
        color->blue  = converted.blue;
        color->black = converted.index;
    }
#endif
}


/**
 * Return the border color of an image.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @return the border color
 */
static PixelColor
image_border_color(const Image *image)
{
    PixelColor border_color = image->border_color;

#if defined(IMAGEMAGICK_7)
    // A border color set from a Pixel has no colorspace and holds the channel
    // values of the image.
    if (border_color.colorspace == UndefinedColorspace)
    {
        border_color.colorspace = image->colorspace;
    }
#endif
    return border_color;
}


/**
 * Convert the border color of an image to a colorspace.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param color the Pixel to modify
 * @param colorspace the colorspace to convert to
 */
static void
border_color_to_colorspace(const Image *image, Pixel *color, ColorspaceType colorspace)
{
    PixelColor border_color = image_border_color(image);

    pixelcolor_to_colorspace(color, &border_color, colorspace);
}


/**
 * Convert a color name to CMYK for a CMYK image, and a CMYK color name to sRGB
 * for other images.
 *
 * No Ruby usage (internal function)
 *
 * @param color the Pixel to modify
 * @param name the color name
 * @param colorspace the colorspace of the image
 */
static void
color_name_to_colorspace(Pixel *color, VALUE name, ColorspaceType colorspace)
{
    PixelColor parsed;
#if !defined(IMAGEMAGICK_7)
    MagickPixel converted;
#endif

    Color_to_PixelColor(&parsed, name);

#if !defined(IMAGEMAGICK_7)
    if (colorspace == CMYKColorspace)
    {
        name = rb_str_to_str(name);
        rm_set_magickpixel(&converted, StringValueCStr(name));
        if (converted.colorspace == CMYKColorspace)
        {
            color->red     = converted.red;
            color->green   = converted.green;
            color->blue    = converted.blue;
            color->opacity = parsed.opacity;
            color->black   = converted.index;
            return;
        }
    }
#endif
    pixelcolor_to_colorspace(color, &parsed, colorspace);
}


/**
 * Convert a Pixel or a color name to the channel values of an image.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - A Pixel is used as it is. A color name is converted to CMYK for a CMYK
 *     image, and a CMYK color name to sRGB for other images.
 *   - Converting a color name calls its to_str, so get the image again afterwards.
 *
 * @param colorspace the colorspace of the image
 * @param color the Pixel to modify
 * @param color_arg the Pixel or the color name
 */
static void
color_to_image_pixel(ColorspaceType colorspace, Pixel *color, VALUE color_arg)
{
    if (!rb_typeddata_is_kind_of(color_arg, &rm_pixel_data_type))
    {
        color_name_to_colorspace(color, color_arg, colorspace);
    }
    else
    {
        Color_to_Pixel(color, color_arg);
    }
}


/**
 * Set a MagickPixel for the image to the channel values of a Pixel.
 *
 * No Ruby usage (internal function)
 *
 * @param image the image
 * @param mpp the MagickPixel to set
 * @param color the Pixel
 */
static void
pixel_to_magickpixel(Image *image, MagickPixel *mpp, const Pixel *color)
{
    rm_init_magickpixel(image, mpp);
    mpp->red   = color->red;
    mpp->green = color->green;
    mpp->blue  = color->blue;
#if defined(IMAGEMAGICK_7)
    mpp->black = color->black;
    mpp->alpha = color->alpha;
#else
    mpp->index   = color->black;
    mpp->opacity = color->opacity;
#endif
}


/**
 * Return the name of a colormap color of an image. The name is in sRGB, even for
 * a CMYK image.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - The colormap of ImageMagick 6 has no black.
 *
 * @param image the image
 * @param color the colormap color
 * @return the color name
 */
static VALUE
colormap_color_name(Image *image, const PixelColor *color)
{
    PixelColor srgb_color = *color;

    if (image->colorspace != CMYKColorspace)
    {
        return rm_pixelcolor_to_color_name(image, &srgb_color);
    }

#if defined(IMAGEMAGICK_7)
    srgb_color.colorspace = CMYKColorspace;
#else
    srgb_color.red   = QuantumRange - color->red;
    srgb_color.green = QuantumRange - color->green;
    srgb_color.blue  = QuantumRange - color->blue;
#endif
    return rm_srgb_pixelcolor_to_color_name(image, &srgb_color);
}


/**
 * Convert a Pixel with the channel values of an image to a colormap color.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - The colormap of ImageMagick 6 has no black, so the black of a CMYK image
 *     is added to the other channels to keep the color.
 *
 * @param image the image
 * @param color the PixelColor to set
 * @param pixel the Pixel
 */
static void
pixel_to_colormap_color(Image *image, PixelColor *color, const Pixel *pixel)
{
#if defined(IMAGEMAGICK_7)
    pixel_to_magickpixel(image, color, pixel);
    rm_set_pixelinfo_alpha(color, pixel->alpha);
#else
    color->red     = pixel->red;
    color->green   = pixel->green;
    color->blue    = pixel->blue;
    color->opacity = pixel->opacity;
    if (image->colorspace == CMYKColorspace)
    {
        double black = QuantumScale * pixel->black;

        color->red   = ClampToQuantum(pixel->red + (QuantumRange - pixel->red) * black);
        color->green = ClampToQuantum(pixel->green + (QuantumRange - pixel->green) * black);
        color->blue  = ClampToQuantum(pixel->blue + (QuantumRange - pixel->blue) * black);
    }
#endif
}


/**
 * Convert a Pixel or a color name to a MagickPixel for the image of an Image
 * object, as color_to_image_pixel does.
 *
 * No Ruby usage (internal function)
 *
 * @param self the Image object
 * @param mpp the MagickPixel to set
 * @param color_arg the Pixel or the color name
 * @return the image, got again after converting the color
 */
static Image *
color_to_magickpixel(VALUE self, MagickPixel *mpp, VALUE color_arg)
{
    Image *image;
    Pixel color;

    image = rm_check_readable(self);
    color_to_image_pixel(image->colorspace, &color, color_arg);
    image = rm_check_readable(self);
    pixel_to_magickpixel(image, mpp, &color);
    return image;
}


/**
 * Return a color name for the color intensity specified by the Magick::Pixel argument.
 *
 * @param pixel_arg [Magick::Pixel, String] the pixel
 * @return [String] the color name
 */
VALUE
Image_to_color(VALUE self, VALUE pixel_arg)
{
    Image *image;
    Pixel color;
    MagickPixel pixel;
    ExceptionInfo *exception;
    char name[MaxTextExtent];

    image = rm_check_readable(self);
    color_to_image_pixel(image->colorspace, &color, pixel_arg);
    image = rm_check_readable(self);

    pixel_to_magickpixel(image, &pixel, &color);

    exception = AcquireExceptionInfo();

    // QueryColorname returns False if the color represented by the PixelPacket
    // doesn't have a "real" name, just a sequence of hex digits. We don't care
    // about that.

#if defined(IMAGEMAGICK_7)
    QueryColorname(image, &pixel, AllCompliance, name, exception);
#else
    QueryMagickColorname(image, &pixel, AllCompliance, name, exception);
#endif
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);

    return rb_str_new2(name);

}


/**
 * Alias for {Image#number_colors}.
 *
 * @return [Integer] number of unique colors
 * @see Image#number_colors
 */
VALUE
Image_total_colors(VALUE self)
{
    return Image_number_colors(self);
}


/**
 * Return the total ink density for a CMYK image.
 *
 * @return [Float] the total ink density
 */
VALUE
Image_total_ink_density(VALUE self)
{
    Image *image;
    double density;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    density = GetImageTotalInkDensity(image, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    density = GetImageTotalInkDensity(image);
    rm_check_image_exception(image, RetainOnError);
#endif

    return rb_float_new(density);
}


/**
 * Changes the opacity value of all the pixels that match color to the value specified by
 * opacity. By default the pixel must match exactly, but you can specify a tolerance level by
 * setting the fuzz attribute on the image.
 *
 * - Default alpha is Magick::TransparentAlpha.
 * - Can use Magick::OpaqueAlpha or Magick::TransparentAlpha, or any
 *   value >= 0 && <= QuantumRange.
 * - Use Image#fuzz= to define the tolerance level.
 *
 * @overload transparent(color, alpha: Magick::TransparentAlpha)
 *   @param color [Magick::Pixel, String] The color
 *   @param alpha alpha [Numeric] the alpha
 *   @return [Magick::Image] a new image
 */
VALUE
Image_transparent(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    MagickPixel color;
    Quantum alpha = TransparentAlpha;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
    VALUE color_obj, kwargs;

    image = rm_check_readable(self);

    rb_scan_args(argc, argv, "1:", &color_obj, &kwargs);
    image = color_to_magickpixel(self, &color, color_obj);
    if (RTEST(kwargs))
    {
        alpha = get_named_alpha_value(kwargs);
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, TransparentPaintImage, new_image, &color, alpha, MagickFalse, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, TransparentPaintImage, new_image, &color, (Quantum)(QuantumRange - alpha), MagickFalse);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif
    if (!okay)
    {
        // Force exception
        DestroyImage(new_image);
        rm_magick_error("TransparentPaintImage failed with no explanation");
    }

    return rm_image_new(new_image);
}


/**
 * Changes the opacity value associated with any pixel between low and high to the value defined by
 * opacity.
 *
 * As there is one fuzz value for the all the channels, the transparent method is not suitable for
 * the operations like chroma, where the tolerance for similarity of two color components (RGB) can
 * be different, Thus we define this method take two target pixels (one low and one high) and all
 * the pixels of an image which are lying between these two pixels are made transparent.
 *
 * @overload transparent_chroma(low, high, invert, alpha: Magick::TransparentAlpha)
 *   @param low [Magick::Pixel, String] The low ends of the pixel range
 *   @param high [Magick::Pixel, String] The high ends of the pixel range
 *   @param invert [Boolean] If true, all pixels outside the range are set to opacity.
 *   @param alpha [Numeric] The desired alpha.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_transparent_chroma(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    Quantum alpha = TransparentAlpha;
    MagickPixel low, high;
    MagickBooleanType invert = MagickFalse;
    MagickBooleanType okay;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif
    VALUE low_obj, high_obj, invert_obj, kwargs;

    image = rm_check_readable(self);

    rb_scan_args(argc, argv, "21:", &low_obj, &high_obj, &invert_obj, &kwargs);

    Color_to_MagickPixel(image, &low, low_obj);
    image = rm_check_readable(self);
    Color_to_MagickPixel(image, &high, high_obj);
    if (invert_obj != Qnil)
    {
        invert = (MagickBooleanType)RTEST(invert_obj);
    }
    if (RTEST(kwargs))
    {
        alpha = get_named_alpha_value(kwargs);
    }

    image = rm_check_readable(self);
    new_image = rm_clone_image(image, self);

#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, TransparentPaintImageChroma, new_image, &low, &high, alpha, invert, exception);
    okay = call.read(self).destroy(new_image).release(exception).run<MagickBooleanType>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, TransparentPaintImageChroma, new_image, &low, &high, (Quantum)(QuantumRange - alpha), invert);
    okay = call.read(self).destroy(new_image).run<MagickBooleanType>();
    rm_check_image_exception(new_image, DestroyOnError);
#endif
    if (!okay)
    {
        // Force exception
        DestroyImage(new_image);
        rm_magick_error("TransparentPaintImageChroma failed with no explanation");
    }

    return rm_image_new(new_image);
}


/**
 * Return the name of the transparent color as a String. The name is in sRGB, even
 * for a CMYK image.
 *
 * @return [String] the name of the transparent color
 */
VALUE
Image_transparent_color(VALUE self)
{
    Image *image = rm_check_readable(self);
    return rm_srgb_pixelcolor_to_color_name(image, &image->transparent_color);
}


/**
 * Set the transparent color to the specified color spec.
 *
 * @param color [Magick::Pixel, String] the transparent color
 * @return [Magick::Pixel, String] the given color
 */
VALUE
Image_transparent_color_eq(VALUE self, VALUE color)
{
    Image *image = rm_check_frozen(self);
    PixelColor transparent_color = image->transparent_color;

    Color_to_PixelColor(&transparent_color, color);
    image = rm_check_frozen(self);
    image->transparent_color = transparent_color;
    return color;
}


/**
 * Creates a horizontal mirror image by reflecting the pixels around the central y-axis while
 * rotating them by 90 degrees.
 *
 * @return [Magick::Image] a new image
 * @see Image#transpose!
 */
VALUE
Image_transpose(VALUE self)
{
    rm_check_readable(self);
    return crisscross(False, self, GVL_FUNC(TransposeImage));
}


/**
 * Creates a horizontal mirror image by reflecting the pixels around the central y-axis while
 * rotating them by 90 degrees.
 * In-place form of {Image#transpose}.
 *
 * @return [Magick::Image] self
 * @see Image#transpose
 */
VALUE
Image_transpose_bang(VALUE self)
{
    rm_check_frozen(self);
    return crisscross(True, self, GVL_FUNC(TransposeImage));
}


/**
 * Creates a vertical mirror image by reflecting the pixels around the central x-axis while rotating
 * them by 270 degrees
 *
 * @return [Magick::Image] a new image
 * @see Image#transverse!
 */
VALUE
Image_transverse(VALUE self)
{
    rm_check_readable(self);
    return crisscross(False, self, GVL_FUNC(TransverseImage));
}

/**
 * Creates a vertical mirror image by reflecting the pixels around the central x-axis while rotating
 * them by 270 degrees
 * In-place form of {Image#transverse}.
 *
 * @return [Magick::Image] self
 * @see Image#transverse
 */
VALUE
Image_transverse_bang(VALUE self)
{
    rm_check_frozen(self);
    return crisscross(True, self, GVL_FUNC(TransverseImage));
}


/**
 * Convenient front-end to CropImage.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Respects fuzz attribute.
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see Image_trim
 * @see Image_trim_bang
 */
static VALUE
trimmer(int bang, int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ExceptionInfo *exception;
    int reset_page = 0;

    switch (argc)
    {
        case 1:
            reset_page = RTEST(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (expecting 0 or 1, got %d)", argc);
            break;
    }

    image = rm_image_get(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, TrimImage, image, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    rm_ensure_result(new_image);

    if (reset_page)
    {
        ResetImagePage(new_image, "0x0+0+0");
    }

    if (bang)
    {
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);
}


/**
 * Removes the edges that are exactly the same color as the corner pixels. Use the fuzz attribute to
 * make trim remove edges that are nearly the same color as the corner pixels.
 *
 * @overload trim(reset = false)
 *   @param reset [Boolean] The trim method retains the offset information in the cropped
 *     image. This may cause the image to appear to be surrounded by blank or black space when viewed
 *     with an external viewer. This only occurs when the image is saved in a format (such as GIF)
 *     that saves offset information. To reset the offset data, use true as the argument to trim.
 *   @return [Magick::Image] a new image
 *   @see Image#trim!
 */
VALUE
Image_trim(int argc, VALUE *argv, VALUE self)
{
    rm_check_readable(self);
    return trimmer(False, argc, argv, self);
}


/**
 * Removes the edges that are exactly the same color as the corner pixels. Use the fuzz attribute to
 * make trim remove edges that are nearly the same color as the corner pixels.
 *
 * @overload trim!(reset = false)
 *   @param reset [Boolean] The trim method retains the offset information in the cropped
 *     image. This may cause the image to appear to be surrounded by blank or black space when viewed
 *     with an external viewer. This only occurs when the image is saved in a format (such as GIF)
 *     that saves offset information. To reset the offset data, use true as the argument to trim.
 *   @return [Magick::Image] self
 *   @see Image#trim
 */
VALUE
Image_trim_bang(int argc, VALUE *argv, VALUE self)
{
    rm_check_frozen(self);
    return trimmer(True, argc, argv, self);
}


/**
 * Get the direction that the image gravitates within the composite.
 *
 * @return [Magick::GravityType] the image gravity
 */
VALUE Image_gravity(VALUE self)
{
    Image *image = rm_check_readable(self);
    return GravityType_find(image->gravity);
}


/**
 * Set the direction that the image gravitates within the composite.
 *
 * @param gravity [Magick::GravityType] the image gravity
 * @return [Magick::GravityType] the given value
 */
VALUE Image_gravity_eq(VALUE self, VALUE gravity)
{
    Image *image = rm_check_frozen(self);
    VALUE_TO_ENUM(gravity, image->gravity, GravityType);
    return gravity;
}


/**
 * Get the image type classification.
 * For example, GrayscaleType.
 * Don't confuse this attribute with the format, that is "GIF" or "JPG".
 *
 * @return [Magick::ImageType] the image type
 */
VALUE Image_image_type(VALUE self)
{
    Image *image;
    ImageType type;
#if defined(IMAGEMAGICK_6)
    ExceptionInfo *exception;
#endif

    image = rm_check_readable(self);
#if defined(IMAGEMAGICK_7)
    type = GetImageType(image);
#else
    exception = AcquireExceptionInfo();
    type = GetImageType(image, exception);
    CHECK_EXCEPTION();

    DestroyExceptionInfo(exception);
#endif

    return ImageType_find(type);
}


/**
 * Set the image type classification.
 *
 * @param image_type [Magick::ImageType] the image type
 * @return [Magick::ImageType] the given type
 */
VALUE Image_image_type_eq(VALUE self, VALUE image_type)
{
    Image *image;
    ImageType type;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);
    VALUE_TO_ENUM(image_type, type, ImageType);
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    SetImageType(image, type, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    SetImageType(image, type);
    rm_check_image_exception(image, RetainOnError);
#endif
    return image_type;
}


/**
 * Removes an artifact from the image. The same as {Image#define} with a nil value, except that it
 * returns self and that the name must be a String.
 *
 * @param artifact [String] the artifact
 * @return [Magick::Image] self
 * @see Image#define
 */
VALUE
Image_undefine(VALUE self, VALUE artifact)
{
    Image *image;
    char *key;

    image = rm_check_frozen(self);
    key = StringValueCStr(artifact);
    image = rm_check_frozen(self);
    DeleteImageArtifact(image, key);
    return self;
}


/**
 * Constructs a new image with one pixel for each unique color in the image. The new image has 1
 * row. The row has 1 column for each unique pixel in the image.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_unique_colors(VALUE self)
{
    Image *image, *new_image;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, UniqueImageColors, image, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Get the units of image resolution.
 *
 * @return [Magick::ResolutionType] the resolution type
 */
VALUE
Image_units(VALUE self)
{
    Image *image = rm_check_readable(self);
    return ResolutionType_find(image->units);
}


/**
 * Set the units of image resolution.
 *
 * - Changing the units between PixelsPerInchResolution and PixelsPerCentimeterResolution converts
 *   the resolution. Changing the units from UndefinedResolution resets the resolution to 0.
 *
 * @param restype [Magick::ResolutionType] the resolution type
 * @return [Magick::ResolutionType] the given value
 */
VALUE
Image_units_eq(VALUE self, VALUE restype)
{
    ResolutionType units;
    Image *image = rm_check_frozen(self);

    VALUE_TO_ENUM(restype, units, ResolutionType);

    if (image->units != units)
    {
        switch (image->units)
        {
            case PixelsPerInchResolution:
                if (units == PixelsPerCentimeterResolution)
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

            case PixelsPerCentimeterResolution:
                if (units == PixelsPerInchResolution)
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

            default:
                // UndefinedResolution
#if defined(IMAGEMAGICK_7)
                image->resolution.x = 0.0;
                image->resolution.y = 0.0;
#else
                image->x_resolution = 0.0;
                image->y_resolution = 0.0;
#endif
                break;
        }

        image->units = units;
    }

    return restype;
}


/**
 * Sharpen an image. "amount" is the percentage of the difference between the original and the blur
 * image that is added back into the original. "threshold" is the threshold in pixels needed to
 * apply the difference amount.
 *
 * No Ruby usage (internal function)
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param radius the radius
 * @param sigma the sigma
 * @param amount the amount
 * @param threshold the threshold
 * @see Image_unsharp_mask
 */
static void
unsharp_mask_args(int argc, VALUE *argv, double *radius, double *sigma,
                  double *amount, double *threshold)
{
    switch (argc)
    {
        case 4:
            *threshold = NUM2DBL(argv[3]);
            if (*threshold < 0.0)
            {
                rb_raise(rb_eArgError, "threshold must be >= 0.0");
            }
        case 3:
            *amount = NUM2DBL(argv[2]);
            if (*amount <= 0.0)
            {
                rb_raise(rb_eArgError, "amount must be > 0.0");
            }
        case 2:
            *sigma = NUM2DBL(argv[1]);
            check_sigma(*sigma);
        case 1:
            *radius = NUM2DBL(argv[0]);
            if (*radius < 0.0)
            {
                rb_raise(rb_eArgError, "radius must be >= 0.0");
            }
        case 0:
            break;

            // This case can't occur if we're called from Image_unsharp_mask_channel
            // because it has already raised an exception for the argc > 4 case.
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 4)", argc);
    }
}


/**
 * Sharpen an image. "amount" is the percentage of the difference between the original and the blur
 * image that is added back into the original. "threshold" is the threshold in pixels needed to
 * apply the difference amount.
 *
 * @overload unsharp_mask(radius = 0.0, sigma = 1.0, amount = 1.0, threshold = 0.05)
 *   @param radius [Numeric] The radius of the Gaussian operator. This value cannot be negative.
 *   @param sigma [Numeric] The standard deviation of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param amount [Numeric] The percentage of the blurred image to be added to the receiver,
 *     specified as a fraction. This value must be greater than 0.0. A value above 1.0
 *     sharpens more strongly.
 *   @param threshold [Numeric] The threshold needed to apply the amount, specified as a fraction,
 *     usually between 0 and 1.0. This value cannot be negative.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_unsharp_mask(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double radius = 0.0, sigma = 1.0, amount = 1.0, threshold = 0.05;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    unsharp_mask_args(argc, argv, &radius, &sigma, &amount, &threshold);
    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, UnsharpMaskImage, image, radius, sigma, amount, threshold, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Sharpen an image. "amount" is the percentage of the difference between the original and the blur
 * image that is added back into the original. "threshold" is the threshold in pixels needed to
 * apply the difference amount.
 *
 * Only the specified channels are sharpened.
 *
 * @overload unsharp_mask_channel(radius = 0.0, sigma = 1.0, amount = 1.0, threshold = 0.05, channel = Magick::AllChannels)
 *   @param radius [Numeric] The radius of the Gaussian operator. This value cannot be negative.
 *   @param sigma [Numeric] The standard deviation of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param amount [Numeric] The percentage of the blurred image to be added to the receiver,
 *     specified as a fraction. This value must be greater than 0.0. A value above 1.0
 *     sharpens more strongly.
 *   @param threshold [Numeric] The threshold needed to apply the amount, specified as a fraction,
 *     usually between 0 and 1.0. This value cannot be negative.
 *   @param channel [Magick::ChannelType] a ChannelType arguments.
 *
 * @overload unsharp_mask_channel(radius = 0.0, sigma = 1.0, amount = 1.0, threshold = 0.05, *channels)
 *   @param radius [Numeric] The radius of the Gaussian operator. This value cannot be negative.
 *   @param sigma [Numeric] The standard deviation of the Gaussian operator.
 *     This value cannot be 0.0.
 *   @param amount [Numeric] The percentage of the blurred image to be added to the receiver,
 *     specified as a fraction. This value must be greater than 0.0. A value above 1.0
 *     sharpens more strongly.
 *   @param threshold [Numeric] The threshold needed to apply the amount, specified as a fraction,
 *     usually between 0 and 1.0. This value cannot be negative.
 *   @param *channels [Magick::ChannelType] one or more ChannelType arguments.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_unsharp_mask_channel(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    ChannelType channels;
    double radius = 0.0, sigma = 1.0, amount = 1.0, threshold = 0.05;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    channels = extract_channels(&argc, argv);
    if (argc > 4)
    {
        raise_ChannelType_error(argv[argc-1]);
    }

    unsharp_mask_args(argc, argv, &radius, &sigma, &amount, &threshold);
    image = rm_check_readable(self);

    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    BEGIN_CHANNEL_CLONE(masked, image, channels);
    DECLARE_GVL_CALL(call, UnsharpMaskImage, masked, radius, sigma, amount, threshold, exception);
    new_image = call.read(self).destroy(masked).release(exception).run<Image *>();
    CHANGE_RESULT_CHANNEL_MASK(new_image);
    END_CHANNEL_CLONE(masked);
#else
    DECLARE_GVL_CALL(call, UnsharpMaskImageChannel, image, channels, radius, sigma, amount, threshold, exception);
    new_image = call.read(self).release(exception).run<Image *>();
#endif
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Soften the edges of an image.
 *
 * @overload vignette(horz_radius = self.columns*0.1+0.5, vert_radius = self.rows*0.1+0.5, radius = 0.0, sigma = 10.0)
 *   @param horz_radius [Numeric] Influences the amount of background color in the horizontal dimension.
 *   @param vert_radius [Numeric] Influences the amount of background color in the vertical dimension.
 *   @param radius [Numeric] Controls the amount of blurring.
 *   @param sigma [Numeric] Controls the amount of blurring. Choose 0 or a very small value to
 *     produce a hard edge.
 *   @return [Magick::Image] a new image
 */
VALUE
Image_vignette(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    long horz_radius, vert_radius;
    double radius = 0.0, sigma = 10.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);

    horz_radius = (long)(image->columns * 0.10 + 0.5);
    vert_radius = (long)(image->rows * 0.10 + 0.5);

    switch (argc)
    {
        case 4:
            sigma = NUM2DBL(argv[3]);
        case 3:
            radius = NUM2DBL(argv[2]);
        case 2:
            vert_radius = NUM2INT(argv[1]);
        case 1:
            horz_radius = NUM2INT(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 4)", argc);
            break;
    }

    check_sigma_range(sigma);

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL(call, VignetteImage, image, radius, sigma, horz_radius, vert_radius, exception);
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Get the "virtual pixels" behave.
 * Virtual pixels are pixels that are outside the boundaries of the image.
 *
 * @return [Magick::VirtualPixelMethod] the VirtualPixelMethod
 */
VALUE
Image_virtual_pixel_method(VALUE self)
{
    Image *image;
    VirtualPixelMethod vpm;

    image = rm_check_readable(self);
    vpm = GetImageVirtualPixelMethod(image);
    return VirtualPixelMethod_find(vpm);
}


/**
 * Specify how "virtual pixels" behave.
 * Virtual pixels are pixels that are outside the boundaries of the image.
 *
 * @param method [Magick::VirtualPixelMethod] the VirtualPixelMethod
 * @return [Magick::VirtualPixelMethod] the given method
 */
VALUE
Image_virtual_pixel_method_eq(VALUE self, VALUE method)
{
    Image *image;
    VirtualPixelMethod vpm;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    image = rm_check_frozen(self);
    VALUE_TO_ENUM(method, vpm, VirtualPixelMethod);
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    SetImageVirtualPixelMethod(image, vpm, exception);
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    SetImageVirtualPixelMethod(image, vpm);
    rm_check_image_exception(image, RetainOnError);
#endif
    return method;
}


/**
 * Composites a watermark image on the target image using the Modulate composite operator. This
 * composite operation operates in the HSL colorspace and combines part of the lightness, part of
 * the saturation, and all of the hue of each pixel in the watermark with the corresponding pixel in
 * the target image
 *
 * @overload watermark(mark, brightness = 1.0, saturation = 1.0, x_off = 0, y_off = 0)
 *   @param mark [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param brightness [Numeric, String] The fraction of the lightness component of the watermark pixels to be
 *     composited onto the target image. Must be a non-negative number or a string in the form
 *     "NN%". If lightness is a number it is interpreted as a percentage. Both 0.25 and "25%" mean
 *     25%. The default is 100%.
 *   @param saturation [Numeric, String] The fraction of the saturation component of the watermark pixels to
 *     be composited onto the target image. Must be a non-negative number or a string in the form
 *     "NN%". If lightness is a number it is interpreted as a percentage. Both 0.25 and "25%" mean
 *     25%. The default is 100%.
 *   @param x_off [Numeric] The offset of the watermark, measured from the left-hand side of the
 *     target image.
 *   @param y_off [Numeric] The offset of the watermark, measured from the top of the target image.
 *
 * @overload watermark(mark, brightness, saturation, gravity, x_off = 0, y_off = 0)
 *   @param mark [Magick::Image, Magick::ImageList] Either an imagelist or an image. If an
 *     imagelist, uses the current image.
 *   @param brightness [Numeric, String] The fraction of the lightness component of the watermark pixels to be
 *     composited onto the target image. Must be a non-negative number or a string in the form
 *     "NN%". If lightness is a number it is interpreted as a percentage. Both 0.25 and "25%" mean
 *     25%. The default is 100%.
 *   @param saturation [Numeric, String] The fraction of the saturation component of the watermark pixels to
 *     be composited onto the target image. Must be a non-negative number or a string in the form
 *     "NN%". If lightness is a number it is interpreted as a percentage. Both 0.25 and "25%" mean
 *     25%. The default is 100%.
 *   @param gravity [Magick::GravityType] the gravity that the offsets are measured from.
 *   @param x_off [Numeric] The x offset of the watermark. It is measured from the right side with
 *     NorthEastGravity, EastGravity or SouthEastGravity, from the position that centers the
 *     watermark with NorthGravity, SouthGravity or CenterGravity, and from the left side otherwise.
 *   @param y_off [Numeric] The y offset of the watermark. It is measured from the bottom with
 *     SouthEastGravity, SouthGravity or SouthWestGravity, from the position that centers the
 *     watermark with EastGravity, WestGravity or CenterGravity, and from the top otherwise.
 *
 * @return [Magick::Image] a new image
 */
VALUE
Image_watermark(int argc, VALUE *argv, VALUE self)
{
    double src_percent = 100.0, dst_percent = 100.0;
    long x_offset = 0L, y_offset = 0L;
    VALUE ovly;

    rm_check_readable(self);

    if (argc < 1)
    {
        rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 6)", argc);
    }

    ovly = rm_cur_image(argv[0]);
    rm_check_readable(ovly);

    if (argc > 3)
    {
        get_composite_offsets(argc-3, &argv[3], self, ovly, &x_offset, &y_offset);
        // There must be 3 arguments left
        argc = 3;
    }

    switch (argc)
    {
        case 3:
            dst_percent = rm_percentage(argv[2], 1.0) * 100.0;
        case 2:
            src_percent = rm_percentage(argv[1], 1.0) * 100.0;
        case 1:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 1 to 6)", argc);
            break;
    }

    return special_composite(self, ovly, src_percent, dst_percent, x_offset, y_offset, ModulateCompositeOp);
}


/**
 * Create a "ripple" effect in the image by shifting the pixels vertically along a sine wave whose
 * amplitude and wavelength is specified by the given parameters.
 *
 * @overload wave(amplitude = 25.0, wavelength = 150.0)
 *   @param amplitude [Numeric] the amplitude
 *   @param wavelength [Numeric] the wave length
 *   @return [Magick::Image] a new image
 */
VALUE
Image_wave(int argc, VALUE *argv, VALUE self)
{
    Image *image, *new_image;
    double amplitude = 25.0, wavelength = 150.0;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 2:
            wavelength = NUM2DBL(argv[1]);
        case 1:
            amplitude = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
            break;
    }

    image = rm_check_readable(self);
    exception = AcquireExceptionInfo();
#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(call, WaveImage, image, amplitude, wavelength, image->interpolate, exception);
#else
    DECLARE_GVL_CALL(call, WaveImage, image, amplitude, wavelength, exception);
#endif
    new_image = call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

    return rm_image_new(new_image);
}


/**
 * Creates a "wet floor" reflection. The reflection is an inverted copy of the image that changes
 * from partially transparent to entirely transparent. By default only the bottom third of the image
 * appears in the reflection.
 *
 * @overload wet_floor(initial = 0.5, rate = 1.0)
 *   @param initial [Numeric] A value between 0.0 and 1.0 that specifies the initial percentage of
 *     transparency. Higher values cause the top of the reflection to be more transparent, lower
 *     values less transparent. The default is 0.5, which means that the top of the reflection is 50%
 *     transparent.
 *   @param rate [Numeric] A non-negative value that specifies how rapidly the reflection transitions
 *     from the initial level of transparency to entirely transparent. The default value is 1.0, which
 *     means that the transition occurs in 1/3 the image height. Values greater than 1.0 speed up the
 *     transition (the reflection will have fewer rows, but at least one), values lower than 1.0 slow
 *     down the transition (the reflection will have more rows). A value of 0.0 means that the level
 *     of transparency will not change.
 *   @return [Magick::Image] a new image
 *   @see http://en.wikipedia.org/wiki/Wet_floor_effect
 */
VALUE
Image_wet_floor(int argc, VALUE *argv, VALUE self)
{
    Image *image, *reflection, *flip_image;
#if defined(IMAGEMAGICK_7)
    const Quantum *p;
    Quantum *q;
    bool has_alpha;
#else
    const PixelPacket *p;
    PixelPacket *q;
#endif
    RectangleInfo geometry;
    long x, y, max_rows;
    double initial = 0.5;
    double rate = 1.0;
    double opacity, step;
    const char *func;
    ExceptionInfo *exception;

    image = rm_check_readable(self);
    switch (argc)
    {
        case 2:
            rate = NUM2DBL(argv[1]);
        case 1:
            initial = NUM2DBL(argv[0]);
        case 0:
            break;
        default:
            rb_raise(rb_eArgError, "wrong number of arguments (%d for 0 to 2)", argc);
            break;
    }


    if (initial < 0.0 || initial > 1.0)
    {
        rb_raise(rb_eArgError, "Initial transparency must be in the range 0.0-1.0 (%g)", initial);
    }
    if (rate < 0.0)
    {
        rb_raise(rb_eArgError, "Transparency change rate must be >= 0.0 (%g)", rate);
    }
    image = rm_check_readable(self);

#if defined(IMAGEMAGICK_7)
    initial *= QuantumRange;
#else
    initial *= TransparentOpacity;
#endif

    // The number of rows in which to transition from the initial level of
    // transparency to complete transparency. rate == 0.0 -> no change.
    if (rate > 0.0)
    {
        double rows = (double)image->rows;
        max_rows = (long)max(min(rows / (3.0 * rate), rows), 1.0);
#if defined(IMAGEMAGICK_7)
        step =  (QuantumRange - initial) / max_rows;
#else
        step =  (TransparentOpacity - initial) / max_rows;
#endif
    }
    else
    {
        max_rows = (long)image->rows;
        step = 0.0;
    }


    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(flip_call, FlipImage, image, exception);
    flip_image = flip_call.read(self).release(exception).run<Image *>();
    rm_check_exception(exception, flip_image, DestroyOnError);
    if (!flip_image)
    {
        DestroyExceptionInfo(exception);
        rm_ensure_result(flip_image);
    }


    // Do not use image from here on, since another thread can destroy it while a warning is written.
    // CropImage takes an offset on the page.
    geometry.x = flip_image->page.x;
    geometry.y = flip_image->page.y;
    geometry.width = flip_image->columns;
    geometry.height = max_rows;
#if defined(IMAGEMAGICK_7)
    has_alpha = flip_image->alpha_trait != UndefinedPixelTrait;
#endif
    DECLARE_GVL_CALL(crop_call, CropImage, flip_image, &geometry, exception);
    reflection = crop_call.read(self).destroy(flip_image).release(exception).run<Image *>();
    DestroyImage(flip_image);
    rm_check_exception(exception, reflection, DestroyOnError);
    if (!reflection)
    {
        DestroyExceptionInfo(exception);
        rm_ensure_result(reflection);
    }


#if defined(IMAGEMAGICK_7)
    DECLARE_GVL_CALL(class_call, SetImageStorageClass, reflection, DirectClass, exception);
    class_call.read(self).destroy(reflection).release(exception).run<void>();
    rm_check_exception(exception, reflection, DestroyOnError);
    DECLARE_GVL_CALL(alpha_call, SetImageAlphaChannel, reflection, ActivateAlphaChannel, exception);
    alpha_call.read(self).destroy(reflection).release(exception).run<void>();
    rm_check_exception(exception, reflection, DestroyOnError);
#else
    DECLARE_GVL_CALL(class_call, SetImageStorageClass, reflection, DirectClass);
    class_call.read(self).destroy(reflection).release(exception).run<void>();
    rm_check_image_exception(reflection, DestroyOnError);


    reflection->matte = MagickTrue;
#endif
    opacity = initial;

    for (y = 0; y < (long) reflection->rows; y++)
    {
#if defined(IMAGEMAGICK_7)
        if (opacity > QuantumRange)
        {
            opacity = QuantumRange;
        }
#else
        if (opacity > TransparentOpacity)
        {
            opacity = TransparentOpacity;
        }
#endif

        DECLARE_GVL_CALL(pixels_call, GetVirtualPixels, reflection, 0, y, reflection->columns, 1, exception);
        p = pixels_call.read(self).keep_thread().destroy(reflection).release(exception).run<decltype(p)>();
        rm_check_exception(exception, reflection, DestroyOnError);
        if (!p)
        {
            func = "AcquireImagePixels";
            goto error;
        }

        q = QueueAuthenticPixels(reflection, 0, y, reflection->columns, 1, exception);

        rm_check_exception(exception, reflection, DestroyOnError);
        if (!q)
        {
            func = "SetImagePixels";
            goto error;
        }

        for (x = 0; x < (long) reflection->columns; x++)
        {
            // Never make a pixel *less* transparent than it already is.
#if defined(IMAGEMAGICK_7)
            // ActivateAlphaChannel does not set the alpha of an image that had none.
            const Quantum alpha = has_alpha ? GetPixelAlpha(reflection, q) : OpaqueAlpha;

            *q = *p;
            SetPixelAlpha(reflection, min(alpha, QuantumRange - (Quantum)opacity), q);

            p += GetPixelChannels(reflection);
            q += GetPixelChannels(reflection);
#else
            q[x] = p[x];
            q[x].opacity = max(q[x].opacity, (Quantum)opacity);
#endif
        }

        DECLARE_GVL_CALL(sync_call, SyncAuthenticPixels, reflection, exception);
        sync_call.read(self).keep_thread().destroy(reflection).release(exception).run<void>();
        rm_check_exception(exception, reflection, DestroyOnError);

        opacity += step;
    }


    DestroyExceptionInfo(exception);
    return rm_image_new(reflection);

    error:
    DestroyExceptionInfo(exception);
    DestroyImage(reflection);
    rb_raise(rb_eRuntimeError, "%s failed on row %lu", func, y);
    return(VALUE)0;
}


/**
 * Forces all pixels above the threshold into white while leaving all pixels below the threshold
 * unchanged.
 *
 * @overload white_threshold(red, green, blue, alpha: alpha)
 *  @param red [Numeric] the number for red channel
 *  @param green [Numeric] the number for green channel
 *  @param blue [Numeric] the number for blue channel
 *  @param alpha [Numeric] the number for alpha channel
 *  @return [Magick::Image] a new image
 *  @see Image#black_threshold
 */
VALUE
Image_white_threshold(int argc, VALUE *argv, VALUE self)
{
    return threshold_image(argc, argv, self, GVL_FUNC(WhiteThresholdImage));
}


/**
 * Copy the filename to the Info and to the Image. Add format prefix if necessary. This complicated
 * code is necessary to handle filenames like the kind Tempfile.new produces, which have an
 * "extension" in the form ".n", which confuses SetMagickInfo. So we don't use SetMagickInfo any
 * longer.
 *
 * No Ruby usage (internal function)
 *
 * @param info the Info
 * @param file the file
 */
void add_format_prefix(Info *info, VALUE file)
{
    char *filename;
    size_t filename_l;
    const MagickInfo *magick_info, *magick_info2;
    ExceptionInfo *exception;
    char magic[MaxTextExtent];
    size_t magic_l;
    size_t prefix_l;
    char *p;

    // Convert arg to string. If an exception occurs raise an error condition.
    if (rb_respond_to(file, rb_intern("path")))
    {
        FilePathStringValue(file);
    }
    file = rb_rescue(RESCUE_FUNC(rb_String), file, RESCUE_EXCEPTION_HANDLER_FUNC(file_arg_rescue), file);

    filename = rm_path2cstr(&file, &filename_l);

    if (*info->magick == '\0')
    {
        memset(info->filename, 0, sizeof(info->filename));
        memcpy(info->filename, filename, (size_t)min(filename_l, MaxTextExtent-1));
        return;
    }

    // If the filename starts with a prefix, and it's a valid image format
    // prefix, then check for a conflict. If it's not a valid format prefix,
    // ignore it.
    p = (char *)memchr(filename, ':', (size_t)filename_l);
    if (p)
    {
        memset(magic, '\0', sizeof(magic));
        magic_l = p - filename;
        if (magic_l >= sizeof(magic)) {
            magic_l = sizeof(magic) - 1;
        }
        memcpy(magic, filename, magic_l);

        exception = AcquireExceptionInfo();
        magick_info = GetMagickInfo(magic, exception);
        CHECK_EXCEPTION();
        DestroyExceptionInfo(exception);

        if (magick_info && magick_info->magick_module)
        {
            // We have to compare the module names because some formats have
            // more than one name. JPG and JPEG, for example.
            exception = AcquireExceptionInfo();
            magick_info2 = GetMagickInfo(info->magick, exception);
            CHECK_EXCEPTION();
            DestroyExceptionInfo(exception);

            if (magick_info2->magick_module && strcmp(magick_info->magick_module, magick_info2->magick_module) != 0)
            {
                rb_raise(rb_eRuntimeError,
                         "filename prefix `%s' conflicts with output format `%s'",
                         magick_info->name, info->magick);
            }

            // The filename prefix already matches the specified format.
            // Just copy the filename as-is.
            memset(info->filename, 0, sizeof(info->filename));
            filename_l = min((size_t)filename_l, sizeof(info->filename));
            memcpy(info->filename, filename, (size_t)filename_l);
            return;
        }
    }

    // The filename doesn't start with a format prefix. Add the format from
    // the image info as the filename prefix.

    memset(info->filename, 0, sizeof(info->filename));
    prefix_l = min(sizeof(info->filename)-1, rm_strnlen_s(info->magick, sizeof(info->magick)));
    memcpy(info->filename, info->magick, prefix_l);
    info->filename[prefix_l++] = ':';

    filename_l = min(sizeof(info->filename) - prefix_l - 1, (size_t)filename_l);
    memcpy(info->filename+prefix_l, filename, (size_t)filename_l);
    info->filename[prefix_l+filename_l] = '\0';

    return;
}


/**
 * Write the image to the file.
 *
 * @param file [File, String] the file
 * @yield [info]
 * @yieldparam info [Magick::Image::Info]
 * @return [Magick::Image] self
 */
VALUE
Image_write(VALUE self, VALUE file)
{
    Image *image;
    Info *info;
    VALUE info_obj;
#if defined(IMAGEMAGICK_7)
    ExceptionInfo *exception;
#endif

    if (OBJ_FROZEN(self))
    {
        write_copy(self, Image_write, file);
        return self;
    }

    info_obj = rm_info_new();
    info = rm_info_get(info_obj);

    image = rm_check_frozen(self);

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
    image = rm_check_frozen(self);
    strlcpy(image->filename, info->filename, sizeof(image->filename));

    rm_sync_image_options(image, info, self);

    info->adjoin = MagickFalse;
#if defined(IMAGEMAGICK_7)
    exception = AcquireExceptionInfo();
    DECLARE_GVL_CALL(call, WriteImage, info, image, exception);
    call.update(self).read(info_obj).release(exception).keep_thread(info->file != NULL).run<void>();
    CHECK_EXCEPTION();
    DestroyExceptionInfo(exception);
#else
    DECLARE_GVL_CALL(call, WriteImage, info, image);
    call.update(self).read(info_obj).keep_thread(info->file != NULL).run<void>();
    rm_check_image_exception(image, RetainOnError);
#endif

    RB_GC_GUARD(info_obj);

    return self;
}

#if defined(IMAGEMAGICK_7)
/**
 * Get the horizontal resolution of the image.
 *
 * @return [Float] the resolution
 */
VALUE
Image_x_resolution(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READERF(x_resolution, resolution.x, dbl);
}

/**
 * Set the horizontal resolution of the image.
 *
 * @param val [Numeric] the resolution
 * @return [Numeric] the given resolution
 */
VALUE
Image_x_resolution_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITERF(x_resolution, resolution.x, dbl);
}

/**
 * Get the vertical resolution of the image.
 *
 * @return [Float] the resolution
 */
VALUE
Image_y_resolution(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READERF(y_resolution, resolution.y, dbl);
}

/**
 * Set the vertical resolution of the image.
 *
 * @param val [Numeric] the resolution
 * @return [Numeric] the given resolution
 */
VALUE
Image_y_resolution_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITERF(y_resolution, resolution.y, dbl);
}
#else
/**
 * Get the horizontal resolution of the image.
 *
 * @return [Float] the resolution
 */
VALUE
Image_x_resolution(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(x_resolution, dbl);
}

/**
 * Set the horizontal resolution of the image.
 *
 * @param val [Numeric] the resolution
 * @return [Numeric] the given resolution
 */
VALUE
Image_x_resolution_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(x_resolution, dbl);
}

/**
 * Get the vertical resolution of the image.
 *
 * @return [Float] the resolution
 */
VALUE
Image_y_resolution(VALUE self)
{
    IMPLEMENT_IMAGE_ATTR_READER(y_resolution, dbl);
}

/**
 * Set the vertical resolution of the image.
 *
 * @param val [Numeric] the resolution
 * @return [Numeric] the given resolution
 */
VALUE
Image_y_resolution_eq(VALUE self, VALUE val)
{
    IMPLEMENT_IMAGE_ATTR_WRITER(y_resolution, dbl);
}
#endif


/**
 * Determine if the argument list is x, y, width, height
 * or
 * gravity, width, height
 * or
 * gravity, x, y, width, height
 *
 * If the 2nd or 3rd, compute new x, y values.
 *
 * The argument list can have a trailing true, false, or nil argument. If
 * present and true, after cropping reset the page fields in the image.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Call xform_image to do the cropping.
 *
 * @param bang whether the bang (!) version of the method was called
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @param self this object
 * @return self if bang, otherwise a new image
 * @see xform_image
 */
static VALUE
cropper(int bang, int argc, VALUE *argv, VALUE self)
{
    VALUE x, y, width, height;
    long nx = 0, ny = 0;
    unsigned long columns, rows;
    int reset_page = 0;
    GravityType gravity;
    Image *image;
    VALUE cropped;

    // Check for a "reset page" trailing argument.
    if (argc >= 1)
    {
        switch (TYPE(argv[argc-1]))
        {
            case T_TRUE:
                reset_page = 1;
                // fall thru
            case T_FALSE:
            case T_NIL:
                argc -= 1;
            default:
                break;
        }
    }

    switch (argc)
    {
        case 5:
            VALUE_TO_ENUM(argv[0], gravity, GravityType);

            x      = argv[1];
            y      = argv[2];
            width  = argv[3];
            height = argv[4];

            nx      = NUM2LONG(x);
            ny      = NUM2LONG(y);
            columns = NUM2ULONG(width);
            rows    = NUM2ULONG(height);
            image = bang ? rm_check_frozen(self) : rm_check_readable(self);

            switch (gravity)
            {
                case NorthEastGravity:
                case EastGravity:
                case SouthEastGravity:
                    nx = image->columns - columns - nx;
                    break;
                case NorthGravity:
                case SouthGravity:
                case CenterGravity:
                    nx += image->columns/2 - columns/2;
                    break;
                default:
                    break;
            }
            switch (gravity)
            {
                case SouthWestGravity:
                case SouthGravity:
                case SouthEastGravity:
                    ny = image->rows - rows - ny;
                    break;
                case EastGravity:
                case WestGravity:
                case CenterGravity:
                    ny += image->rows/2 - rows/2;
                    break;
                case NorthEastGravity:
                case NorthGravity:
                default:
                    break;
            }

            // CropImage takes an offset from the page, not from the image.
            x = LONG2NUM(image->page.x + nx);
            y = LONG2NUM(image->page.y + ny);
            // Another to_int call could change the page.
            width  = ULONG2NUM(columns);
            height = ULONG2NUM(rows);
            break;
        case 4:
            x      = argv[0];
            y      = argv[1];
            width  = argv[2];
            height = argv[3];
            break;
        case 3:

            // Convert the width & height arguments to unsigned longs.
            // Compute the x & y offsets from the gravity and then
            // convert them to VALUEs.
            VALUE_TO_ENUM(argv[0], gravity, GravityType);
            width   = argv[1];
            height  = argv[2];
            columns = NUM2ULONG(width);
            rows    = NUM2ULONG(height);

            image = bang ? rm_check_frozen(self) : rm_check_readable(self);

            switch (gravity)
            {
                case ForgetGravity:
                case NorthWestGravity:
                    nx = 0;
                    ny = 0;
                    break;
                case NorthGravity:
                    nx = (long)(image->columns - columns) / 2;
                    ny = 0;
                    break;
                case NorthEastGravity:
                    nx = image->columns - columns;
                    ny = 0;
                    break;
                case WestGravity:
                    nx = 0;
                    ny = (long)(image->rows - rows) / 2;
                    break;
                case EastGravity:
                    nx = image->columns - columns;
                    ny = (long)(image->rows - rows) / 2;
                    break;
                case SouthWestGravity:
                    nx = 0;
                    ny = image->rows - rows;
                    break;
                case SouthGravity:
                    nx = (long)(image->columns - columns) / 2;
                    ny = image->rows - rows;
                    break;
                case SouthEastGravity:
                    nx = image->columns - columns;
                    ny = image->rows - rows;
                    break;
                case CenterGravity:
                    nx = (long)(image->columns - columns) / 2;
                    ny = (long)(image->rows - rows) / 2;
                    break;
#if defined(IMAGEMAGICK_6)
                case StaticGravity:
                    rb_raise(rb_eNotImpError, "`StaticGravity' is not supported");
                    break;
#endif
            }

            // CropImage takes an offset from the page, not from the image.
            x = LONG2NUM(image->page.x + nx);
            y = LONG2NUM(image->page.y + ny);
            // Another to_int call could change the page.
            width  = ULONG2NUM(columns);
            height = ULONG2NUM(rows);
            break;
        default:
            if (reset_page)
            {
                rb_raise(rb_eArgError, "wrong number of arguments (%d for 4, 5, or 6)", argc);
            }
            else
            {
                rb_raise(rb_eArgError, "wrong number of arguments (%d for 3, 4, or 5)", argc);
            }
            break;
    }

    cropped = xform_image(bang, self, x, y, width, height, GVL_FUNC(CropImage));
    if (reset_page)
    {
        image = rm_image_get(cropped);
        ResetImagePage(image, "0x0+0+0");
    }

    RB_GC_GUARD(x);
    RB_GC_GUARD(y);
    RB_GC_GUARD(width);
    RB_GC_GUARD(height);

    return cropped;
}


// aliases for common use of structure types; ChopImage, CropImage, ShaveImage
typedef GVL_STRUCT_TYPE(ChopImage) GVL_STRUCT_TYPE(xform_image);

/**
 * Call one of the image transformation functions.
 *
 * No Ruby usage (internal function)
 *
 * @param bang whether the bang (!) version of the method was called
 * @param self this object
 * @param x x position of start of region
 * @param y y position of start of region
 * @param width width of region
 * @param height height of region
 * @param xformer the transformation function
 * @return self if bang, otherwise a new image
 */
static VALUE
xform_image(int bang, VALUE self, VALUE x, VALUE y, VALUE width, VALUE height, gvl_function_t fp)
{
    Image *image, *new_image;
    RectangleInfo rect;
    ExceptionInfo *exception;

    rect.x      = NUM2LONG(x);
    rect.y      = NUM2LONG(y);
    rect.width  = NUM2ULONG(width);
    rect.height = NUM2ULONG(height);
    image = bang ? rm_check_frozen(self) : rm_check_readable(self);

    exception = AcquireExceptionInfo();

    DECLARE_GVL_CALL_FP(call, xform_image, fp, image, &rect, exception);
    bang ? call.update(self) : call.read(self);
    new_image = call.release(exception).run<Image *>();

    // An exception can occur in either the old or the new images
    rm_check_exception(exception, new_image, DestroyOnError);
    DestroyExceptionInfo(exception);

#if defined(IMAGEMAGICK_6)
    if (rm_should_raise_exception(&image->exception, RetainExceptionRetention))
    {
        DestroyImageList(new_image);
        rm_check_image_exception(image, RetainOnError);
    }
#endif

    if (bang)
    {
        rm_ensure_result(new_image);
        replace_image(self, new_image);
        return self;
    }

    return rm_image_new(new_image);

}


/**
 * Remove all the ChannelType arguments from the end of the argument list.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - Returns DefaultChannels if no channel arguments were found.
 *   - Returns the number of remaining arguments.
 *
 * @param argc number of input arguments
 * @param argv array of input arguments
 * @return A ChannelType value suitable for passing into an xMagick function.
 */
ChannelType extract_channels(int *argc, VALUE *argv)
{
    VALUE arg;
    ChannelType channels, ch_arg;

    channels = UndefinedChannel;
    while (*argc > 0)
    {
        arg = argv[(*argc)-1];

        // Stop when you find a non-ChannelType argument
        if (CLASS_OF(arg) != Class_ChannelType)
        {
            break;
        }
        VALUE_TO_ENUM(arg, ch_arg, ChannelType);
        channels = (ChannelType)(channels | ch_arg);
        *argc -= 1;
    }

    if (channels == 0)
    {
        channels = DefaultChannels;
    }

    RB_GC_GUARD(arg);

    return channels;
}


/**
 * Raise TypeError when an non-ChannelType object is unexpectedly encountered.
 *
 * No Ruby usage (internal function)
 *
 * @param arg the argument
 */
void
raise_ChannelType_error(VALUE arg)
{
    rb_raise(rb_eTypeError, "argument must be a ChannelType value (%s given)",
             rb_class2name(CLASS_OF(arg)));
}


/**
 * Destroy an ImageMagick image.
 *
 * No Ruby usage (internal function)
 *
 * Notes:
 *   - A NULL Image pointer indicates that the image has already been destroyed
 *     by Image#destroy!
 *
 * @param image the image
 */
void rm_image_destroy(Image *image)
{
    if (image != NULL)
    {
        DestroyImage(image);
    }
}

/**
 * Free the data of an Image object.
 *
 * No Ruby usage (internal function)
 *
 * @param ptr pointer to the MagickImage
 */
static void
rm_image_free(void *ptr)
{
    MagickImage *magick_image = (MagickImage *)ptr;

    rm_image_destroy(magick_image->image);
    xfree(magick_image);
}

/**
  * Get Image object size.
  *
  * No Ruby usage (internal function)
  *
  * @param ptr pointer to the MagickImage
  */
static size_t
rm_image_memsize(const void *ptr)
{
    const MagickImage *magick_image = (const MagickImage *)ptr;

    return sizeof(MagickImage) + (magick_image->image ? sizeof(Image) : 0);
}
