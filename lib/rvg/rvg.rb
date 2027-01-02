# frozen_string_literal: true

# Copyright (c) 2002 - 2009 Timothy P. Hunter
# Copyright (c) 2009 -      RMagick contributors

require 'rmagick'
require 'rvg/misc'
require 'rvg/describable'
require 'rvg/stylable'
require 'rvg/transformable'
require 'rvg/stretchable'
require 'rvg/text'
require 'rvg/embellishable'
require 'rvg/container'
require 'rvg/pathdata'
require 'rvg/clippath'
require 'rvg/paint'
require 'rvg/units'

# RVG is the main class in this library. All graphic elements
# must be contained within an RVG object.
module Magick
  class RVG
    include Stylable
    include Transformable
    include Stretchable
    include Embellishable
    include Describable
    include Duplicatable

    WORD_SEP = / / # Regexp to separate words

    private

    # #use draws neither the canvas nor the background image. A copy of the canvas would only
    # take memory, and a destroyed image cannot be copied.
    def instance_variables_to_copy
      not_copied = [:@canvas]
      not_copied << :@background_image if @background_image&.destroyed?
      super - not_copied
    end

    # background_fill defaults to 'none'. If background_fill has been set to something
    # else, combine it with the background_fill_opacity.
    def bgfill
      color = @background_fill&.dup
      return Magick::Pixel.from_color('none') unless color

      # With HDRI, ImageMagick 7 gives 'rgba(255,0,0,100%)' 255 times the largest alpha.
      color.alpha = color.alpha.clamp(0, Magick::QuantumRange) * @background_fill_opacity
      color
    end

    def filled_canvas
      bgcolor = bgfill
      Magick::Image.new(Integer(@width), Integer(@height)) { |options| options.background_color = bgcolor }
    end

    def tiled_background_image
      texture = Magick::TextureFill.new(@background_image)
      return Magick::Image.new(@width, @height, texture) unless @background_image.alpha?

      canvas = filled_canvas
      texture.fill(canvas)
      # Image#rotate and others fill the corners with this color. Keep the default of Image.new.
      canvas.background_color = 'white'
      canvas
    end

    def fitted_background_image
      fitted = @background_image.resize_to_fit(@width, @height)
      return fitted if fitted.columns == @width && fitted.rows == @height

      # composite! does not convert the colorspace.
      fitted.colorspace = Magick::SRGBColorspace
      filled_canvas.composite!(fitted, Magick::CenterGravity, Magick::OverCompositeOp)
    end

    def positioned_background_image
      return @background_image.copy if @width == @background_image.columns && @height == @background_image.rows

      case @background_position
      when :tiled
        tiled_background_image
      when :fit
        fitted_background_image
      else # :scaled
        @background_image.resize(@width, @height)
      end
    end

    def new_canvas
      canvas = if @background_pattern
                 Magick::Image.new(@width, @height, @background_pattern)
               elsif @background_image
                 positioned_background_image
               else
                 filled_canvas
               end
      canvas[:desc] = @desc if @desc
      canvas[:title] = @title if @title
      canvas[:metadata] = @metadata if @metadata
      canvas
    end

    if ENV['debug_prim']
      def print_gc(gc)
        primitives = gc.inspect.split("\n")
        indent = 0
        primitives.each do |cmd|
          indent -= 1 if cmd['pop ']
          print('   ' * indent, cmd, "\n")
          indent += 1 if cmd['push ']
        end
      end
    end

    public

    # The background image specified by background_image=
    attr_reader :background_image
    # The background image layout specified by background_position=
    attr_reader :background_position
    # The background fill color specified by background_fill=
    attr_reader :background_fill
    # The background fill color opacity specified by background_fill_opacity=
    attr_reader :background_fill_opacity
    # The image after drawing has completed
    attr_reader :canvas
    # For embedded RVG objects, the x-axis coordinate of the upper-left corner.
    # After #viewbox is called, the min_x argument of #viewbox.
    attr_reader :x
    # For embedded RVG objects, the y-axis coordinate of the upper-left corner.
    # After #viewbox is called, the min_y argument of #viewbox.
    attr_reader :y
    attr_reader :width, :height

    # Sets an image to use as the canvas background. See background_position= for layout options.
    def background_image=(bg_image)
      warn 'background_image= has no effect in nested RVG objects' if @nested
      raise ArgumentError, "background image must be an Image (got #{bg_image.class})" if bg_image && !bg_image.is_a?(Magick::Image)

      @background_image = bg_image
    end

    # Sets an object to use to fill the canvas background.
    # The object must have a <tt>fill</tt> method. See the <b>Fill Classes</b>
    # section in the RMagick doc for more information.
    def background_pattern=(filler)
      warn 'background_pattern= has no effect in nested RVG objects' if @nested
      @background_pattern = filler
    end

    # How to position the background image on the canvas. One of the following symbols:
    # [:scaled] Scale the image to the canvas width and height.
    # [:tiled]  Tile the image across the canvas. The background color shows through
    #        the transparent parts of the image.
    # [:fit] Scale the image to fit within the canvas while retaining the
    #        image proportions. Center the image on the canvas. Color any part of
    #        the canvas not covered by the image with the background color.
    def background_position=(pos)
      warn 'background_position= has no effect in nested RVG objects' if @nested
      bg_pos = pos.to_s.downcase
      raise ArgumentError, "background position must be `scaled', `tiled', or `fit' (#{pos} given)" unless %w[scaled tiled fit].include?(bg_pos)

      @background_position = bg_pos.to_sym
    end

    # Sets the canvas background color. Either a Magick::Pixel or a color name.
    # The default fill is "none", that is, transparent black.
    def background_fill=(color)
      warn 'background_fill= has no effect in nested RVG objects' if @nested
      if color.is_a?(Magick::Pixel)
        @background_fill = color
      else
        begin
          @background_fill = Magick::Pixel.from_color(color)
        rescue Magick::ImageMagickError
          raise ArgumentError, "unknown color `#{color}'"
        rescue TypeError
          raise TypeError, "cannot convert #{color.class} into Pixel"
        rescue StandardError
          raise ArgumentError, "argument must be a color name or a Pixel (got #{color.class})"
        end
      end
    end

    # Opacity of the background fill color, a number between 0.0 (transparent) and
    # 1.0 (as opaque as the color itself). It multiplies the alpha of the color.
    # The default is 1.0 when the background_fill= attribute has been set.
    def background_fill_opacity=(opacity)
      warn 'background_fill_opacity= has no effect in nested RVG objects' if @nested
      begin
        @background_fill_opacity = Float(opacity)
      rescue ArgumentError
        raise ArgumentError, "background_fill_opacity must be a number between 0 and 1 (#{opacity} given)"
      end
    end

    # Draw a +width+ x +height+ image. The image is specified by calling
    # one or more drawing methods on the RVG object.
    # You can group the drawing method calls in the optional associated block.
    # To place a nested RVG object at [+x+, +y+] in its container, use
    # RVG::StructureConstructors#rvg.
    #
    # Drawing occurs on a +canvas+ created by the #draw method. By default the
    # canvas is transparent. You can specify a different canvas with the
    # #background_fill= or #background_image= methods.
    #
    # RVG objects are _containers_. That is, styles and transforms defined
    # on the object are used by contained objects such as shapes, text, and
    # groups unless overridden by an inner container or the object itself.
    def initialize(width = nil, height = nil)
      super
      @width = width
      @height = height
      @content = Content.new
      @canvas = nil
      @background_fill = nil
      @background_fill_opacity = 1.0 # applies only if background_fill= is used
      @background_position = :scaled
      @background_pattern, @background_image, @desc, @title, @metadata = nil
      @x = 0.0
      @y = 0.0
      @nested = false
      yield(self) if block_given?
    end

    # Construct a canvas or reuse an existing canvas.
    # Execute drawing commands. Return the canvas.
    def draw
      raise StandardError, 'draw not permitted in nested RVG objects' if @nested

      canvas = @canvas ||= new_canvas # allow drawing over existing canvas
      gc = Utility::GraphicContext.new
      add_outermost_primitives(gc, whole_canvas: @transforms.empty?)
      pp(self) if ENV['debug_rvg']
      print_gc(gc) if ENV['debug_prim']

      page = canvas.page
      begin
        # Text is placed relative to the page, but shapes are not.
        canvas.page = Magick::Rectangle.new(0, 0, 0, 0)
        gc.draw(canvas)
      ensure
        canvas.page = page
      end
      canvas
    end

    # Accept #use arguments. Use (x,y) to generate an additional translate.
    # Override @width and @height if new values are supplied.
    # @private
    def ref(x, y, rw, rh)
      translate(x, y) if x != 0 || y != 0
      @width = rw if rw
      @height = rh if rh
    end

    # Used by Magick::Embellishable.rvg to set non-0 x- and y-coordinates
    # @private
    def corner(x, y)
      @nested = true
      @x = Float(x)
      @y = Float(y)
      translate(@x, @y) if @x != 0.0 || @y != 0.0
    end

    # Primitives for the outermost RVG object
    # @private
    def add_outermost_primitives(gc, whole_canvas: false)
      add_transform_primitives(gc)
      gc.push
      add_viewbox_primitives(@width, @height, gc)
      gc.forget_clip_path if whole_canvas
      add_style_primitives(gc)
      @content.each { |element| element.add_primitives(gc) }
      gc.pop
      self
    end

    # Primitives for nested RVG objects
    # @private
    def add_primitives(gc)
      raise ArgumentError, 'RVG width or height undefined' if @width.nil? || @height.nil?
      return self if @width.zero? || @height.zero?

      gc.push
      add_outermost_primitives(gc)
      gc.pop
    end
  end # end class RVG
end # end module Magick
