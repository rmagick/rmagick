# frozen_string_literal: true

# Copyright (c) 2002 - 2009 Timothy P. Hunter
# Copyright (c) 2009 -      RMagick contributors

module Magick
  class RVG
    module PreserveAspectRatio
      #--
      #   Included in Stretchable module and Image class
      #++
      # Specifies how the image within a viewport should be scaled.
      # [+align+] a combination of 'xMin', 'xMid', or 'xMax', followed by
      #           'YMin', 'YMid', or 'YMax'
      # [+meet_or_slice+] one of 'meet' or 'slice'
      def preserve_aspect_ratio(align, meet_or_slice = 'meet')
        @align = align.to_s
        if @align != 'none'
          m = /\A(xMin|xMid|xMax)(YMin|YMid|YMax)\z/.match(@align)
          raise(ArgumentError, "unknown alignment specifier: #{@align}") unless m
        end

        if meet_or_slice
          meet_or_slice = meet_or_slice.to_s.downcase
          raise(ArgumentError, "specifier must be `meet' or `slice' (got #{meet_or_slice})") unless %w[meet slice].include?(meet_or_slice)

          @meet_or_slice = meet_or_slice
        end
        yield(self) if block_given?
        self
      end
    end # module PreserveAspectRatio

    # The methods in this module describe the user-coordinate space.
    # RVG and Pattern objects are stretchable.
    module Stretchable
      private

      # Use align attribute to compute x- and y-offset from viewport's upper-left corner.
      # The arguments are the space that the scaled viewbox leaves in the viewport.
      def align_to_viewport(free_width, free_height)
        tx = case @align
             when /\AxMin/
               0
             when NilClass, /\AxMid/
               free_width / 2.0
             when /\AxMax/
               free_width
             end

        ty = case @align
             when /YMin\z/
               0
             when NilClass, /YMid\z/
               free_height / 2.0
             when /YMax\z/
               free_height
             end
        [tx, ty]
      end

      # Establish the viewbox as necessary
      def add_viewbox_primitives(width, height, gc)
        # Do not store the defaults, because #use can change the width and height after a drawing.
        vbx_x = @vbx_x || 0.0
        vbx_y = @vbx_y || 0.0
        vbx_width = @vbx_width || width
        vbx_height = @vbx_height || height

        sx = width / vbx_width
        sy = height / vbx_height
        if @align == 'none'
          tx = 0
          ty = 0
        else
          sx = sy = @meet_or_slice == 'meet' ? [sx, sy].min : [sx, sy].max
          tx, ty = align_to_viewport(width - (vbx_width * sx), height - (vbx_height * sy))
        end

        # Establish clipping path around the current viewport
        name = __id__.to_s
        gc.define_clip_path(name) do
          gc.path("M0,0 l#{width},0 l0,#{height} l-#{width},0 l0,-#{height}z")
        end

        gc.clip_path(name)
        # Add a non-scaled translation if meet or slice
        gc.translate(tx, ty) if tx.abs > 1.0e-10 || ty.abs > 1.0e-10
        # Scale viewbox as necessary
        gc.scale(sx, sy) if (sx - 1.0).abs > Float::EPSILON || (sy - 1.0).abs > Float::EPSILON
        # Add a scaled translation if non-0 origin
        gc.translate(-vbx_x, -vbx_y) if vbx_x.abs != 0.0 || vbx_y.abs != 0
      end

      def initialize(*_args)
        super()
        @vbx_x, @vbx_y, @vbx_width, @vbx_height = nil
        @meet_or_slice = 'meet'
        @align = nil
      end

      public

      include PreserveAspectRatio

      # Describe a user coordinate system to be imposed on the viewbox.
      # The arguments must be numbers and the +width+ and +height+
      # arguments must not be negative.
      def viewbox(x, y, width, height)
        begin
          @vbx_x = Float(x)
          @vbx_y = Float(y)
          @vbx_width = Float(width)
          @vbx_height = Float(height)
        rescue ArgumentError
          raise ArgumentError, "arguments must be convertable to float (got #{x.class}, #{y.class}, #{width.class}, #{height.class})"
        end
        raise(ArgumentError, "viewbox width must be > 0 (#{@vbx_width} given)") unless @vbx_width >= 0
        raise(ArgumentError, "viewbox height must be > 0 (#{@vbx_height} given)") unless @vbx_height >= 0

        # return the user-coordinate space attributes if defined
        class << self
          unless defined? @redefined
            @redefined = true
            define_method(:x) { @vbx_x }
            define_method(:y) { @vbx_y }
            define_method(:width) { @vbx_width }
            define_method(:height) { @vbx_height }
          end
        end

        yield(self) if block_given?
        self
      end
    end # module Stretchable
  end # class RVG
end # module Magick
