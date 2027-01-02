# frozen_string_literal: true

# Copyright (c) 2002 - 2009 Timothy P. Hunter
# Copyright (c) 2009 -      RMagick contributors

module Magick
  class RVG
    class ClipPath
      include ShapeConstructors
      include UseConstructors
      include TextConstructors
      include Describable
      include Stylable
      include Duplicatable

      # Create a clipping path. Within the block create an outline
      # from one or more paths, basic shapes, text objects, or +use+.
      # Everything drawn within the outline will be displayed.
      # Anything drawn outside the outline will not.
      #
      # If the clipping path contains a +use+, it
      # must directly reference path, basic shape, or text objects.
      #
      # Attach the clipping path to an object with the :clip_path style.
      def initialize(clip_path_units = 'userSpaceOnUse')
        super()
        raise ArgumentError, "undefined value for clip path units: #{clip_path_units}" unless %w[userSpaceOnUse objectBoundingBox].include?(clip_path_units)

        @clip_path_units = clip_path_units
        @content = Content.new
        yield(self) if block_given?
      end

      # @private
      def add_primitives(gc, _style)
        definition = gc.record do
          gc.clip_units(@clip_path_units)
          @content.each { |element| element.add_primitives(gc) }
        end
        # ImageMagick does not draw the path again for a shape if its group uses the same name, but each
        # element has its own bounding box.
        name = @clip_path_units == 'objectBoundingBox' ? gc.new_name(self) : gc.definition_name(self, definition)
        gc.define_clip_path(name) { gc.append(definition) }
        gc.clip_path(name)
      end
    end # class ClipPath
  end # class RVG
end # module Magick
