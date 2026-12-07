# frozen_string_literal: true

module ImageMagickVersion
  # Magick::IMAGEMAGICK_VERSION drops the patch level, such as the 37 of 7.1.2-37.
  def imagemagick_version_at_least?(version)
    numbers = ->(text) { text.scan(/\d+/).map { |number| Integer(number, 10) } }
    (numbers.call(Magick::Magick_version.split[1]) <=> numbers.call(version)) >= 0
  end
end
