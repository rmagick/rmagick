# frozen_string_literal: true

# Copyright (c) 2002 - 2009 Timothy P. Hunter
# Copyright (c) 2009 -      RMagick contributors

# Text-related classes
module Magick
  class RVG
    # The current text position while a Text object is drawn. Each drawing has its own, since a
    # Pattern or a ClipPath can be drawn many times.
    # @private
    TextCursor = Struct.new(:x, :y)
    private_constant :TextCursor

    # Base class for Tspan, Tref and Text.
    class TextBase
      include Stylable
      include Duplicatable

      private

      def initialize(text)
        super()
        @text = text.to_s if text
        @dx = @dy = 0
        @rotation = 0
        @tspans = Content.new
        yield(self) if block_given?
      end

      public

      # Create a new text chunk. Each chunk can have its own initial position and styles.
      # If <tt>x</tt> and <tt>y</tt> are omitted the text starts at the current text
      # position. Yields the new chunk to a block if one is present.
      def tspan(text, x = nil, y = nil, &)
        tspan = Tspan.new(text, x, y, &)
        tspan.parent = self
        @tspans << tspan
        tspan
      end

      # Add <tt>x</tt> and <tt>y</tt> to the current text position.
      def d(x, y = 0)
        @dx, @dy = Magick::RVG.convert_to_float(x, y)
        yield(self) if block_given?
        self
      end

      # Rotate the text about the current text position.
      def rotate(degrees)
        @rotation = Magick::RVG.convert_to_float(degrees)[0]
        yield(self) if block_given?
        self
      end

      # We do our own transformations.
      # @private
      def add_primitives(gc)
        add_text_primitives(gc, TextCursor.new(cx, cy))
      end

      # @private
      def add_text_primitives(gc, cursor)
        cursor.x += @dx
        cursor.y += @dy
        return if !@text && @tspans.empty?

        gc.push
        if @rotation != 0
          gc.translate(cursor.x, cursor.y)
          gc.rotate(@rotation)
          gc.translate(-cursor.x, -cursor.y)
        end
        add_style_primitives(gc)
        if @text
          x2, y2 = gc.text(cursor.x, cursor.y, @text)
          cursor.x += x2
          cursor.y += y2
        end
        @tspans.each do |tspan|
          tspan.add_text_primitives(gc, cursor)
        end
        gc.pop
      end
    end # class TextBase

    # Tspan and Tref shared methods - cx, cy are those of the parent Text object.
    # @private
    module TextLink
      def add_text_primitives(gc, cursor)
        cursor.x = @x if @x
        cursor.y = @y if @y
        super
      end

      def cx
        @parent ? @parent.cx : 0.0
      end

      def cy
        @parent ? @parent.cy : 0.0
      end

      def cx=(x)
        @parent.cx = x
      end

      def cy=(y)
        @parent.cy = y
      end
    end # module TextLink

    # @private
    class Tref < TextBase
      include TextLink

      def initialize(obj, x, y, parent)
        @x, @y = Magick::RVG.convert_to_float(x, y, :allow_nil)
        super(nil)
        @tspans << obj
        @parent = parent
      end
    end # class Tref

    # @private
    class Tspan < TextBase
      include TextLink

      attr_accessor :parent

      # Define a text segment starting at (<tt>x</tt>, <tt>y</tt>).
      # If <tt>x</tt> and <tt>y</tt> are omitted the segment starts
      # at the current text position.
      #
      # Tspan objects can contain Tspan objects.
      def initialize(text = nil, x = nil, y = nil, &)
        @x, @y = Magick::RVG.convert_to_float(x, y, :allow_nil)
        super(text, &)
      end
    end # class Tspan

    class Text < TextBase
      # @private
      attr_accessor :cx, :cy

      # Define a text string starting at [<tt>x</tt>, <tt>y</tt>].
      # Use the RVG::TextConstructors#text method to create Text objects in a container.
      #
      #  container.text(100, 100, "Simple text").styles(:font=>'Arial')
      #
      # Text objects can contain Tspan objects.
      #
      #  container.text(100, 100).styles(:font=>'Arial') do |t|
      #     t.tspan("Red text").styles(:fill=>'red')
      #     t.tspan("Blue text").styles(:fill=>'blue')
      #  end
      def initialize(x = 0, y = 0, text = nil, &)
        @cx, @cy = Magick::RVG.convert_to_float(x, y)
        super(text, &)
      end

      # Reference a Tspan object. <tt>x</tt> and <tt>y</tt> are just
      # like <tt>x</tt> and <tt>y</tt> in RVG::TextBase#tspan
      def tref(obj, x = nil, y = nil)
        raise ArgumentError, "wrong argument type #{obj.class} (expected Tspan)" unless obj.is_a?(Tspan)

        obj = obj.deep_copy
        obj.parent = self
        tref = Tref.new(obj, x, y, self)
        @tspans << tref
        tref
      end
    end # class Text

    # Methods that construct text objects within a container
    module TextConstructors
      # Draw a text string at (<tt>x</tt>,<tt>y</tt>). The string can
      # be omitted. Optionally, define text chunks within the associated
      # block.
      def text(x = 0, y = 0, text = nil, &)
        t = Text.new(x, y, text, &)
        @content << t
        t
      end
    end # module TextConstructors
  end # class RVG
end # module Magick
