# frozen_string_literal: true

module ImageMagickVersion
  # Magick::IMAGEMAGICK_VERSION drops the patch level, such as the 37 of 7.1.2-37.
  def imagemagick_version_at_least?(version)
    Gem::Version.new(Magick::Magick_version.split[1].tr('-', '.')) >= Gem::Version.new(version.tr('-', '.'))
  end
end
