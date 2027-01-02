# frozen_string_literal: true

# Copyright (c) 2002 - 2009 Timothy P. Hunter
# Copyright (c) 2009 -      RMagick contributors

module Magick
  class RVG
    # This is a standard deep_copy method that is used in most classes.
    # Thanks to Robert Klemme.
    # The copy is not frozen, because #use and #tref change it.
    module Duplicatable
      def deep_copy(h = {})
        # Prevent recursion. If we reach the
        # object we started with, stop copying.
        copy = h[__id__]
        unless copy
          h[__id__] = copy = self.class.allocate
          instance_variables_to_copy.each do |ivar|
            ivalue = instance_variable_get(ivar)
            cvalue = if ivalue.is_a?(NilClass) || ivalue.is_a?(Symbol) || ivalue.is_a?(Float) || ivalue.is_a?(Integer) || ivalue.is_a?(FalseClass) || ivalue.is_a?(TrueClass)
                       ivalue
                     elsif ivalue.respond_to?(:deep_copy)
                       ivalue.deep_copy(h)
                     elsif ivalue.respond_to?(:dup)
                       ivalue.dup
                     else
                       ivalue
                     end
            copy.instance_variable_set(ivar, cvalue)
          end
        end
        copy
      end

      private

      def instance_variables_to_copy
        instance_variables
      end
    end # module Duplicatable

    # Convert an array of method arguments to Float objects. If any
    # cannot be converted, raise ArgumentError and issue a message.
    def self.fmsg(*args)
      "at least one argument cannot be converted to Float (got #{args.map(&:class).join(', ')})"
    end

    def self.convert_to_float(*args)
      allow_nil = false
      if args.last == :allow_nil
        allow_nil = true
        args.pop
      end
      begin
        fargs = args.map { |a| allow_nil && a.nil? ? a : Float(a) }
      rescue ArgumentError, TypeError
        raise ArgumentError, fmsg(*args)
      end
      fargs
    end

    def self.convert_one_to_float(arg)
      begin
        farg = Float(arg)
      rescue ArgumentError, TypeError
        raise ArgumentError, "argument cannot be converted to Float (got #{arg.class})"
      end
      farg
    end
  end # class RVG
end # module Magick

module Magick
  class RVG
    class Utility
      class TextStrategy
        # ImageMagick 7 rounds the widths up to integers, and the errors add up in text that is drawn glyph by
        # glyph. So measure the glyphs at this size. ImageMagick 6 does not round them up. Without Raqm, each
        # glyph has an integer width, which does not scale.
        MEASURING_SIZE = 500
        SCALABLE_WIDTHS = Magick::IMAGEMAGICK_VERSION.to_i >= 7 && Magick::Magick_delegates.include?('raqm')
        # A larger difference in ems is not kerning. The glyphs have other shapes side by side, as in Burmese.
        MAX_KERNING = 0.35
        LETTER = /[\p{Latin}\p{Greek}\p{Cyrillic}\p{Han}\p{Hiragana}\p{Katakana}\p{Hangul}]/u
        private_constant :MEASURING_SIZE, :SCALABLE_WIDTHS, :MAX_KERNING, :LETTER

        def initialize(context, text = '')
          @ctx = context
          @ctx.shadow.affine = @ctx.text_attrs.affine
          @prefix = text.chars.reverse_each.lazy.filter_map { |char| measuring_prefix(char) }.first
        end

        # In some fonts, such as Noto Serif CJK, the widths and the kerning of punctuation and digits depend
        # on the script of the last letter before them, or of the first letter of the text.
        def measuring_prefix(glyph)
          letter = glyph[LETTER] if unicode?(glyph)
          "#{letter.match?(/\p{Latin}/u) ? 'a' : letter}|" if letter
        end

        # ImageMagick takes other bytes for Latin-1, or for other characters.
        def unicode?(text)
          text.ascii_only? || (text.encoding == Encoding::UTF_8 && text.valid_encoding?)
        end

        # The ascent and descent are the same for every text in the font.
        def base_metrics
          @base_metrics ||= @ctx.shadow.get_type_metrics('aa')
        end

        def glyph_metrics(glyph_orientation, glyph)
          h = (line_height + 0.5).to_i
          w = text_width(glyph)
          if glyph_orientation.zero? || glyph_orientation == 180
            [w, h]
          else
            [h, w]
          end
        end

        # ImageMagick draws smaller text at 1pt.
        def font_size
          size = @ctx.text_attrs.font_size
          size > 1 ? size : 1.0
        end

        # How far the text that follows would start. This is not the width that ImageMagick gives, which has the
        # part of the last glyph that sticks out, such as an accent. Fonts have no kerning before '|'.
        # Adwaita Sans has kerning between '|' and some letters, so letters get no prefix.
        def text_width(text, prefix = @prefix)
          prefix = nil unless unicode?(text) && text.match?(/\A[^[:alpha:]\p{M}]/u)
          measure("#{prefix}#{text}|") - measure("#{prefix}|")
        end

        def measure(text)
          @widths ||= {}
          @widths[text] ||= begin
            draw, scale = measuring_draw
            draw.get_type_metrics(text).width * scale
          rescue Magick::ImageMagickError
            raise if draw.equal?(@ctx.shadow)

            # A bitmap font, such as Noto Color Emoji, has only its own sizes.
            @measuring_draw = [@ctx.shadow, 1]
            retry
          end
        end

        def measuring_draw
          @measuring_draw ||= if SCALABLE_WIDTHS && font_size < MEASURING_SIZE
                                [@ctx.shadow.dup.tap { |draw| draw.pointsize = MEASURING_SIZE }, font_size / MEASURING_SIZE]
                              else
                                [@ctx.shadow, 1]
                              end
        end

        def split_words(text)
          if text.valid_encoding?
            words = text.split(::Magick::RVG::WORD_SEP)
            return words if words.any? && text.end_with?(words.last)

            # The -1 keeps the spaces at the end of the text. If the text ends with a word, it would
            # add a space for a WORD_SEP that matches an empty string, such as //.
            return text.split(::Magick::RVG::WORD_SEP, -1)
          end

          # A Regexp cannot match text that has invalid bytes, so split only the parts between them.
          words = [String.new(encoding: text.encoding)]
          text.each_char.chunk(&:valid_encoding?).each do |valid, chars|
            part = chars.join
            first, *rest = valid ? split_words(part) : [part]
            words.last << first
            words.concat(rest)
          end
          words
        end

        # An accent in a separate character belongs to the glyph before it. String#grapheme_clusters
        # loses the bytes of an incomplete character at the end, so do not use it for invalid parts.
        def split_glyphs(word)
          return word.grapheme_clusters if word.valid_encoding?

          word.each_char.chunk(&:valid_encoding?).flat_map { |valid, chars| valid ? chars.join.grapheme_clusters : chars }
        end

        def text_rel_coords(text)
          y_rel_coords = []
          x_rel_coords = []
          first_word = true
          split_words(text).each do |word|
            unless first_word
              wx, wy = get_word_spacing
              x_rel_coords << wx
              y_rel_coords << wy
            end
            first_word = false
            split_glyphs(word).each do |glyph|
              wx, wy = get_letter_spacing(glyph)
              x_rel_coords << wx
              y_rel_coords << wy
            end
          end
          [x_rel_coords, y_rel_coords]
        end

        # Glyphs that are drawn one by one lose the kerning that ImageMagick applies to text.
        def kern(rel_coords, text)
          glyphs = split_words(text).flat_map { |word| [' ', *split_glyphs(word)] }.drop(1)
          prefix = glyphs.lazy.filter_map { |glyph| measuring_prefix(glyph) }.first
          kerned = rel_coords.dup
          glyphs.each_cons(2).with_index do |(glyph, next_glyph), index|
            prefix = measuring_prefix(glyph) || prefix
            kerned[index] += text_width(glyph, prefix) - text_width(glyph) + kerning(glyph, next_glyph, prefix)
          end
          kerned
        end

        def kerning(glyph, next_glyph, prefix = @prefix)
          pair = glyph + next_glyph
          return 0 unless unicode?(pair)

          distance = text_width(pair, prefix) - text_width(glyph, prefix) - text_width(next_glyph, prefix)
          distance.abs < MAX_KERNING * font_size ? distance : 0
        end

        def anchor_offset(length)
          case @ctx.text_attrs.text_anchor
          when :end
            length
          when :middle
            length / 2.0
          else
            0
          end
        end

        # How far baseline_shift moves the text down. In vertical text, this is to the left.
        def shift_baseline
          case shift = @ctx.text_attrs.baseline_shift
          when :baseline
            0
          when :sub
            line_height / 2
          when :super
            -line_height / 2
          when String
            -line_height * shift.to_f / 100
          else
            -shift
          end
        end

        def line_height
          base_metrics.ascent - base_metrics.descent
        end

        def render_glyph(glyph_orientation, x, y, glyph)
          if glyph_orientation.zero?
            @ctx.gc.text(x, y, glyph)
          else
            @ctx.gc.push
            @ctx.gc.translate(x, y)
            @ctx.gc.rotate(glyph_orientation)
            @ctx.gc.translate(-x, -y)
            @ctx.gc.text(x, y, glyph)
            @ctx.gc.pop
          end
        end
      end # class TextStrategy

      class LRTextStrategy < TextStrategy
        def get_word_spacing
          @word_space ||= glyph_metrics(@ctx.text_attrs.glyph_orientation_horizontal, ' ')[0]
          [@word_space + @ctx.text_attrs.word_spacing, 0]
        end

        def get_letter_spacing(glyph)
          gx, gy = glyph_metrics(@ctx.text_attrs.glyph_orientation_horizontal, glyph)
          [gx + @ctx.text_attrs.letter_spacing, gy]
        end

        # Where the glyph is drawn from, relative to the bottom left corner of the box of the rotated glyph.
        def glyph_origin(glyph)
          case @ctx.text_attrs.glyph_orientation_horizontal
          when 90
            [-base_metrics.descent, -text_width(glyph)]
          when 180
            [text_width(glyph), -base_metrics.ascent]
          when 270
            [base_metrics.ascent, 0]
          else
            [0, 0]
          end
        end

        def render(x, y, text)
          x_rel_coords = text_rel_coords(text).first
          x_rel_coords = kern(x_rel_coords, text) if @ctx.text_attrs.glyph_orientation_horizontal.zero?
          dx = x_rel_coords.sum

          # We're handling the anchoring.
          @ctx.gc.push
          @ctx.gc.text_anchor(Magick::StartAnchor)
          offset = anchor_offset(dx)
          x -= offset

          y += shift_baseline

          first_word = true
          split_words(text).each do |word|
            x += x_rel_coords.shift unless first_word
            first_word = false
            split_glyphs(word).each do |glyph|
              origin_x, origin_y = glyph_origin(glyph)
              render_glyph(@ctx.text_attrs.glyph_orientation_horizontal, x + origin_x, y + origin_y, glyph)
              x += x_rel_coords.shift
            end
          end

          @ctx.gc.pop
          [dx - offset, 0]
        end
      end     # class LRTextStrategy

      class RLTextStrategy < TextStrategy
        def render(_x, _y, _text)
          raise NotImplementedError
        end
      end     # class RLTextStrategy

      class TBTextStrategy < TextStrategy
        def get_word_spacing
          @word_space ||= glyph_metrics(@ctx.text_attrs.glyph_orientation_vertical, ' ')[1]
          [0, @word_space + @ctx.text_attrs.word_spacing]
        end

        def get_letter_spacing(glyph)
          gx, gy = glyph_metrics(@ctx.text_attrs.glyph_orientation_vertical, glyph)
          [gx, gy + @ctx.text_attrs.letter_spacing]
        end

        def render(x, y, text)
          x_rel_coords, y_rel_coords = text_rel_coords(text)
          y_rel_coords = kern(y_rel_coords, text) if @ctx.text_attrs.glyph_orientation_vertical == 90
          dx = x_rel_coords.max
          dy = y_rel_coords.sum

          # We're handling the anchoring.
          @ctx.gc.push
          @ctx.gc.text_anchor(Magick::StartAnchor)
          offset = anchor_offset(dy)
          y -= offset

          # Align the first glyph such that its center
          # is aligned on x and its top is aligned on y.
          line_center = (base_metrics.ascent + base_metrics.descent) / 2

          case @ctx.text_attrs.glyph_orientation_vertical
          when 0
            x -= dx / 2
            y += base_metrics.ascent
          when 90
            x -= line_center
          when 180
            x += dx / 2
            y -= base_metrics.descent
          when 270
            x += line_center
            y += y_rel_coords.shift - @ctx.text_attrs.letter_spacing
            y_rel_coords << 0 # since we used an element we need to add a dummy
          end

          x -= shift_baseline

          first_word = true
          split_words(text).each do |word|
            unless first_word
              y += y_rel_coords.shift
              x_rel_coords.shift
            end
            first_word = false
            split_glyphs(word).each do |glyph|
              case @ctx.text_attrs.glyph_orientation_vertical
              when 0, 90, 270
                x_shift = (dx - x_rel_coords.shift) / 2
              when 180
                x_shift = -(dx - x_rel_coords.shift) / 2
              end

              render_glyph(@ctx.text_attrs.glyph_orientation_vertical, x + x_shift, y, glyph)
              y += y_rel_coords.shift
            end
          end

          @ctx.gc.pop
          [0, dy - offset]
        end
      end # class TBTextStrategy

      # Handle "easy" text
      class DefaultTextStrategy < TextStrategy
        def render(x, y, text)
          @ctx.gc.text(x, y, text)
          dx = @ctx.shadow.get_type_metrics(text).width
          [dx - anchor_offset(dx), 0]
        end
      end # class NormalTextStrategy
    end # class Utility
  end # class RVG
end # module Magick

module Magick
  class RVG
    class Utility
      class TextAttributes
        WRITING_MODE = %w[lr-tb lr rl-tb rl tb-rl tb].freeze

        def initialize
          @affine = []
          @affine << Magick::AffineMatrix.new(1, 0, 0, 1, 0, 0)
          @baseline_shift = []
          @baseline_shift << :baseline
          @font_size = []
          @font_size << 12.0
          @glyph_orientation_horizontal = []
          @glyph_orientation_horizontal << 0
          @glyph_orientation_vertical = []
          @glyph_orientation_vertical << 90
          @letter_spacing = []
          @letter_spacing << 0
          @text_anchor = []
          @text_anchor << :start
          @word_spacing = []
          @word_spacing << 0
          @writing_mode = []
          @writing_mode << 'lr-tb'
        end

        def push
          @affine.push(@affine.last.dup)
          @baseline_shift.push(@baseline_shift.last)
          @font_size.push(@font_size.last)
          @text_anchor.push(@text_anchor.last)
          @writing_mode.push(@writing_mode.last.dup)
          @glyph_orientation_vertical.push(@glyph_orientation_vertical.last)
          @glyph_orientation_horizontal.push(@glyph_orientation_horizontal.last)
          @letter_spacing.push(@letter_spacing.last)
          @word_spacing.push(@word_spacing.last)
        end

        def pop
          @affine.pop
          @baseline_shift.pop
          @font_size.pop
          @text_anchor.pop
          @writing_mode.pop
          @glyph_orientation_vertical.pop
          @glyph_orientation_horizontal.pop
          @letter_spacing.pop
          @word_spacing.pop
        end

        def set_affine(sx, rx, ry, sy, tx, ty)
          @affine[-1].sx = sx
          @affine[-1].rx = rx
          @affine[-1].ry = ry
          @affine[-1].sy = sy
          @affine[-1].tx = tx
          @affine[-1].ty = ty
        end

        def affine
          @affine[-1]
        end

        def baseline_shift
          @baseline_shift[-1]
        end

        def baseline_shift=(value)
          @baseline_shift[-1] = value
        end

        def font_size
          @font_size[-1]
        end

        def font_size=(points)
          @font_size[-1] = points
        end

        def text_anchor
          @text_anchor[-1]
        end

        def text_anchor=(anchor)
          @text_anchor[-1] = anchor
        end

        def glyph_orientation_vertical
          @glyph_orientation_vertical[-1]
        end

        def glyph_orientation_vertical=(angle)
          @glyph_orientation_vertical[-1] = angle
        end

        def glyph_orientation_horizontal
          @glyph_orientation_horizontal[-1]
        end

        def glyph_orientation_horizontal=(angle)
          @glyph_orientation_horizontal[-1] = angle
        end

        def letter_spacing
          @letter_spacing[-1]
        end

        def letter_spacing=(value)
          @letter_spacing[-1] = value
        end

        def non_default?
          @baseline_shift[-1] != :baseline || @letter_spacing[-1] != 0 ||
            @word_spacing[-1] != 0 || @writing_mode[-1][/\Alr/].nil? ||
            @glyph_orientation_horizontal[-1] != 0
        end

        def word_spacing
          @word_spacing[-1]
        end

        def word_spacing=(value)
          @word_spacing[-1] = value
        end

        def writing_mode
          @writing_mode[-1]
        end

        def writing_mode=(mode)
          @writing_mode[-1] = WRITING_MODE.include?(mode) ? mode : 'lr-tb'
        end
      end # class TextAttributes

      # ImageMagick has only one clipping path for the whole image. It removes the path at the end of the
      # graphic context that has it, and does not go back to the one around it. So this class closes the
      # contexts inside of the outer path and opens them again before the next shape.
      class ClipPathRestorer
        # ImageMagick 7.1.2-37 and 6.9.13-62 raise an error if the masks and patterns of an image cost more
        # than this. Each one costs 1 for every MASK_PIXELS pixels.
        MAX_COST = 4096
        MASK_PIXELS = 512 * 512

        SHAPE = /\A(?:circle|ellipse|image|line|path|polygon|polyline|rectangle|roundrectangle|text) /n
        PAINT = /\A(?:fill|stroke) "(.+)"/n

        class Context
          attr_reader :primitives, :clip_path, :masks
          attr_accessor :clipped_by, :pattern_cost

          def initialize(parent = nil)
            @parent = parent
            @clip_path = parent&.clip_path
            @clipped_by = parent&.clipped_by
            @primitives = []
            @masks = 0
            @pattern_cost = 0
          end

          def own_clip_path?
            @clip_path != @parent&.clip_path
          end

          # The last path replaces the ones before it.
          def add_clip_path(clip_path)
            @primitives.delete("clip-path #{@clip_path}")
            @primitives << "clip-path #{clip_path}"
            @clip_path = clip_path
            @masks = 2
          end
        end

        # What is drawn on the same image: the canvas, a pattern or a clipping path.
        class Layer
          attr_reader :contexts
          attr_accessor :name, :area, :drawn_path, :masks, :pattern_cost

          def initialize(area = 0)
            @area = area
            @contexts = [Context.new]
            @masks = 0
            @pattern_cost = 0
          end

          def cost
            (@masks * [@area.fdiv(MASK_PIXELS).ceil, 1].max) + @pattern_cost
          end
        end
        private_constant :MAX_COST, :MASK_PIXELS, :SHAPE, :PAINT, :Context, :Layer

        def initialize(area)
          @layers = [Layer.new(area)]
          @pattern_costs = {}
          @bounding_box_paths = Set.new
          @restored = []
          @reopened = false
        end

        # Returns nil if the primitives can stay as they are, or if ImageMagick would refuse the result.
        def restore(primitives)
          primitives.each do |primitive|
            add(primitive)
            return nil if @layers.last.cost > MAX_COST
          end
          @restored if @reopened
        end

        private

        def add(primitive)
          layer = @layers.last
          context = layer.contexts.last
          if primitive == :forget_clip_path
            context.clipped_by = nil
            return
          end

          # The text in a primitive can have any encoding.
          command = primitive.b
          # ImageMagick draws a pattern when it is set. Opening its context again later would draw it twice.
          reopen_contexts if SHAPE.match?(command) || @pattern_costs.key?(command[PAINT, 1])
          @restored << primitive

          case command
          when 'push defs'
            @layers.push(Layer.new)
          when 'pop defs'
            @layers.pop
          when /\Apush pattern (\S+) \S+ \S+ (\S+) (\S+)/n
            layer.name = ::Regexp.last_match(1)
            layer.area = (::Regexp.last_match(2).to_f + 0.5).floor * (::Regexp.last_match(3).to_f + 0.5).floor
            layer.masks += 1
          when 'pop pattern'
            @pattern_costs[layer.name] = layer.cost
          when /\Apush clip-path (.+)/n
            layer.name = ::Regexp.last_match(1)
          when 'clip-units objectBoundingBox'
            @bounding_box_paths << layer.name
          when 'push graphic-context'
            layer.contexts.push(Context.new(context))
          when 'pop graphic-context'
            layer.contexts.pop
          when SHAPE
            add_shape(layer, context) if context.own_clip_path?
          when /\Aclip-path (.+)/n
            context.add_clip_path(::Regexp.last_match(1))
            # The bounding box is only known while the shape that has the path is drawn.
            context.clipped_by = @bounding_box_paths.include?(context.clip_path) ? nil : context
            layer.drawn_path = context
            layer.masks += 2
          when PAINT
            context.primitives << primitive
            cost = @pattern_costs.fetch(::Regexp.last_match(1), 0)
            context.pattern_cost += cost
            layer.pattern_cost += cost
          else
            context.primitives << primitive
          end
        end

        # ImageMagick draws the path once more before the shape, with the current style.
        def add_shape(layer, context)
          layer.masks += 1
          layer.drawn_path = context
          context.add_clip_path(context.clip_path)
        end

        def reopen_contexts
          layer = @layers.last
          clipped_by = layer.contexts.last.clipped_by
          return if clipped_by.nil? || clipped_by.equal?(layer.drawn_path)

          contexts = layer.contexts.drop(layer.contexts.index(clipped_by))
          contexts.length.times { @restored << 'pop graphic-context' }
          contexts.each { |context| @restored.push('push graphic-context', *context.primitives) }
          layer.masks += contexts.sum(&:masks)
          layer.pattern_cost += contexts.sum(&:pattern_cost)
          layer.drawn_path = clipped_by
          @reopened = true
        end
      end # class ClipPathRestorer

      class ClippedDraw < Magick::Draw
        attr_reader :primitives

        def initialize
          super
          @primitives = []
          @appended = []
        end

        def primitive(primitive)
          super
          @primitives << primitive
          self
        end

        def append(draw)
          # The draw owns the images that its primitives refer to.
          @appended << draw
          draw.primitives.each { |item| item == :forget_clip_path ? forget_clip_path : primitive(item) }
        end

        # Call this if the current clipping path does not cut anything off.
        def forget_clip_path
          @primitives << :forget_clip_path
        end

        def draw(image)
          primitives = ClipPathRestorer.new(image.columns * image.rows).restore(@primitives)
          return super if primitives.nil?

          restored = Magick::Draw.new
          primitives.each { |primitive| restored.primitive(primitive) }
          restored.draw(image)
          self
        end
      end # class ClippedDraw

      class GraphicContext
        FONT_STRETCH = {
          normal: Magick::NormalStretch,
          ultra_condensed: Magick::UltraCondensedStretch,
          extra_condensed: Magick::ExtraCondensedStretch,
          condensed: Magick::CondensedStretch,
          semi_condensed: Magick::SemiCondensedStretch,
          semi_expanded: Magick::SemiExpandedStretch,
          expanded: Magick::ExpandedStretch,
          extra_expanded: Magick::ExtraExpandedStretch,
          ultra_expanded: Magick::UltraExpandedStretch
        }.freeze

        FONT_STYLE = {
          normal: Magick::NormalStyle,
          italic: Magick::ItalicStyle,
          oblique: Magick::ObliqueStyle
        }.freeze

        FONT_WEIGHT = {
          normal: Magick::NormalWeight,
          bold: Magick::BoldWeight,
          bolder: Magick::BolderWeight,
          lighter: Magick::LighterWeight
        }.freeze

        TEXT_ANCHOR = {
          start: Magick::StartAnchor,
          middle: Magick::MiddleAnchor,
          end: Magick::EndAnchor
        }.freeze

        ANCHOR_TO_ALIGN = {
          start: Magick::LeftAlign,
          middle: Magick::CenterAlign,
          end: Magick::RightAlign
        }.freeze

        TEXT_DECORATION = {
          none: Magick::NoDecoration,
          underline: Magick::UnderlineDecoration,
          overline: Magick::OverlineDecoration,
          line_through: Magick::LineThroughDecoration
        }.freeze

        # Older versions slant by sin(angle) for skewX, and by -tan(angle / 2) for skewY.
        im_version = Magick::Magick_version.split[1].split(/[.-]/).values_at(0, 1, 2, 3).map!(&:to_i)
        SKEW_BY_TANGENT = (im_version <=> [7, 1, 2, 37]) >= 0
        private_constant :SKEW_BY_TANGENT

        TEXT_STRATEGIES = {
          'lr-tb' => LRTextStrategy,
          'lr' => LRTextStrategy,
          'rl-tb' => RLTextStrategy,
          'rl' => RLTextStrategy,
          'tb-rl' => TBTextStrategy,
          'tb' => TBTextStrategy
        }.freeze

        def self.degrees_to_radians(deg)
          Math::PI * (deg % 360.0) / 180.0
        end

        private

        def closest_right_angle(deg)
          deg = Magick::RVG.convert_one_to_float(deg)
          ((deg % 360) / 90).round % 4 * 90
        end

        def init_matrix
          @rx = @ry = 0
          @sx = @sy = 1
          @tx = @ty = 0
        end

        def concat_matrix
          curr = @text_attrs.affine
          sx = curr.sx * @sx + curr.ry * @rx
          rx = curr.rx * @sx + curr.sy * @rx
          ry = curr.sx * @ry + curr.ry * @sy
          sy = curr.rx * @ry + curr.sy * @sy
          tx = curr.sx * @tx + curr.ry * @ty + curr.tx
          ty = curr.rx * @tx + curr.sy * @ty + curr.ty
          @text_attrs.set_affine(sx, rx, ry, sy, tx, ty)
          init_matrix
        end

        public

        attr_reader :gc, :text_attrs

        def initialize
          @gc = ClippedDraw.new
          @shadow = []
          @shadow << Magick::Draw.new
          @text_attrs = TextAttributes.new
          @name_count = 0
          @definition_names = {}
          init_matrix
        end

        def method_missing(meth_id, *args, &)
          @gc.__send__(meth_id, *args, &)
        end

        def affine(sx, rx, ry, sy, tx, ty)
          sx, rx, ry, sy, tx, ty = Magick::RVG.convert_to_float(sx, rx, ry, sy, tx, ty)
          @gc.affine(sx, rx, ry, sy, tx, ty)
          @sx = sx
          @rx = rx
          @ry = ry
          @sy = sy
          @tx = tx
          @ty = ty
          concat_matrix
          nil
        end

        def baseline_shift(value)
          @text_attrs.baseline_shift = case value
                                       when 'baseline', 'sub', 'super'
                                         value.to_sym
                                       when /\A\s*[-+]?\d*\.?\d+%\s*\z/
                                         Regexp.last_match(0)
                                       when Numeric
                                         value
                                       else
                                         :baseline
                                       end
          nil
        end

        def font(name)
          @gc.font(name)
          @shadow[-1].font = name
          nil
        end

        def font_family(name)
          @gc.font_family(name)
          @shadow[-1].font_family = name
          nil
        end

        def font_size(points)
          @gc.font_size(points)
          @shadow[-1].pointsize = points
          @text_attrs.font_size = Float(points)
          nil
        end

        def font_stretch(stretch)
          stretch = FONT_STRETCH.fetch(stretch.to_sym, Magick::NormalStretch)
          @gc.font_stretch(stretch)
          @shadow[-1].font_stretch = stretch
          nil
        end

        def font_style(style)
          style = FONT_STYLE.fetch(style.to_sym, Magick::NormalStyle)
          @gc.font_style(style)
          @shadow[-1].font_style = style
          nil
        end

        def font_weight(weight)
          # If the arg is not in the hash use it directly. Handles numeric values.
          weight = FONT_WEIGHT.fetch(weight.to_sym, Magick::NormalWeight) unless weight.is_a?(Numeric)
          @gc.font_weight(weight)
          @shadow[-1].font_weight = weight
          nil
        end

        def glyph_orientation_horizontal(deg)
          @text_attrs.glyph_orientation_horizontal = closest_right_angle(deg)
          nil
        end

        def glyph_orientation_vertical(deg)
          @text_attrs.glyph_orientation_vertical = closest_right_angle(deg)
          nil
        end

        def inspect
          @gc.inspect
        end

        def letter_spacing(value)
          @text_attrs.letter_spacing = Magick::RVG.convert_one_to_float(value)
          nil
        end

        # ImageMagick uses the last definition of a name for all elements.
        def new_name(object)
          @name_count += 1
          "rvg#{object.__id__}-#{@name_count}"
        end

        # An object can have several definitions, because its text uses the style of the element.
        def definition_name(object, definition)
          # The name of an image is different each time RVG::Image draws it.
          items = definition.primitives.reject { |item| item.start_with?('image ') }
          @definition_names[[object.__id__, items]] ||= new_name(object)
        end

        # Returns what the block draws as a separate ClippedDraw.
        def record
          gc = @gc
          @gc = ClippedDraw.new
          yield
          @gc
        ensure
          @gc = gc
        end

        # ImageMagick draws the content of a pattern without the transformations around it.
        def pattern(name, x, y, width, height)
          @gc.pattern(name, x, y, width, height) do
            @text_attrs.push
            @text_attrs.set_affine(1, 0, 0, 1, 0, 0)
            yield
            @text_attrs.pop
          end
          nil
        end

        # How far an image can be enlarged along each axis, without the matrix shrinking it again in
        # another direction.
        def zoom_limits
          affine = @text_attrs.affine
          x = Math.hypot(affine.sx, affine.rx)
          y = Math.hypot(affine.ry, affine.sy)
          cosine = ((affine.sx * affine.ry) + (affine.rx * affine.sy)) / (x * y)
          return [1.0, 1.0] if cosine.abs >= 1.0

          shrink = Math.sqrt(1.0 - cosine.abs)
          [x * shrink, y * shrink]
        end

        def push
          @gc.push
          @shadow.push(@shadow.last.dup)
          @text_attrs.push
          nil
        end

        def pop
          @gc.pop
          @shadow.pop
          @text_attrs.pop
          nil
        end

        def rotate(degrees)
          degrees = Magick::RVG.convert_one_to_float(degrees)
          @gc.rotate(degrees)
          @sx =  Math.cos(GraphicContext.degrees_to_radians(degrees))
          @rx =  Math.sin(GraphicContext.degrees_to_radians(degrees))
          @ry = -Math.sin(GraphicContext.degrees_to_radians(degrees))
          @sy =  Math.cos(GraphicContext.degrees_to_radians(degrees))
          concat_matrix
          nil
        end

        def scale(sx, sy)
          sx, sy = Magick::RVG.convert_to_float(sx, sy)
          @gc.scale(sx, sy)
          @sx = sx
          @sy = sy
          concat_matrix
          nil
        end

        def shadow
          @shadow.last
        end

        def skewx(degrees)
          degrees = Magick::RVG.convert_one_to_float(degrees)
          @gc.skewx(degrees)
          radians = GraphicContext.degrees_to_radians(degrees)
          @ry = SKEW_BY_TANGENT ? Math.tan(radians) : Math.sin(radians)
          concat_matrix
          nil
        end
        alias skewX skewx

        def skewy(degrees)
          degrees = Magick::RVG.convert_one_to_float(degrees)
          @gc.skewy(degrees)
          radians = GraphicContext.degrees_to_radians(degrees)
          @rx = SKEW_BY_TANGENT ? Math.tan(radians) : -Math.tan(radians / 2.0)
          concat_matrix
          nil
        end
        alias skewY skewy

        def stroke_width(width)
          width = Magick::RVG.convert_one_to_float(width)
          @gc.stroke_width(width)
          @shadow[-1].stroke_width = width
          nil
        end

        def text(x, y, text)
          return [0, 0] if text.empty?

          text_renderer = if @text_attrs.non_default?
                            TEXT_STRATEGIES[@text_attrs.writing_mode].new(self, text)
                          else
                            DefaultTextStrategy.new(self)
                          end

          text_renderer.render(x, y, text)
        end

        def text_anchor(anchor)
          anchor = anchor.to_sym
          anchor_enum = TEXT_ANCHOR.fetch(anchor, Magick::StartAnchor)
          @gc.text_anchor(anchor_enum)
          align = ANCHOR_TO_ALIGN.fetch(anchor, Magick::LeftAlign)
          @shadow[-1].align = align
          @text_attrs.text_anchor = anchor
          nil
        end

        def text_decoration(decoration)
          decoration = TEXT_DECORATION.fetch(decoration.to_sym, Magick::NoDecoration)
          @gc.decorate(decoration)
          @shadow[-1].decorate = decoration
          nil
        end

        def translate(tx, ty)
          tx, ty = Magick::RVG.convert_to_float(tx, ty)
          @gc.translate(tx, ty)
          @tx = tx
          @ty = ty
          concat_matrix
          nil
        end

        def word_spacing(value)
          @text_attrs.word_spacing = Magick::RVG.convert_one_to_float(value)
          nil
        end

        def writing_mode(mode)
          @text_attrs.writing_mode = mode
          nil
        end
      end # class GraphicContext
    end # class Utility
  end # class RVG
end # module Magick
