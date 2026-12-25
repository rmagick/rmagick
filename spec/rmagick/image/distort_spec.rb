# frozen_string_literal: true

RSpec.describe Magick::Image, '#distort' do
  it 'works' do
    image = described_class.new(200, 200)

    expect { image.distort(Magick::AffineDistortion, [2, 60, 2, 60, 32, 60, 32, 60, 2, 30, 17, 35]) }.not_to raise_error
    expect { image.distort(Magick::AffineProjectionDistortion, [1, 0, 0, 1, 0, 0]) }.not_to raise_error
    expect { image.distort(Magick::BilinearDistortion, [7, 40, 4, 30, 4, 124, 4, 123, 85, 122, 100, 123, 85, 2, 100, 30]) }.not_to raise_error
    expect { image.distort(Magick::PerspectiveDistortion, [7, 40, 4, 30,   4, 124, 4, 123, 85, 122, 100, 123, 85, 2, 100, 30]) }.not_to raise_error
    expect { image.distort(Magick::ScaleRotateTranslateDistortion, [28, 24, 0.4, 0.8 - 110, 37.5, 60]) }.not_to raise_error
    expect { image.distort(Magick::ScaleRotateTranslateDistortion, [28, 24, 0.4, 0.8 - 110, 37.5, 60], true) }.not_to raise_error
    expect { image.distort }.to raise_error(ArgumentError)
    expect { image.distort(Magick::AffineDistortion) }.to raise_error(ArgumentError)
    expect { image.distort(1, [1]) }.to raise_error(TypeError)
    expect { image.distort(Magick::AffineDistortion, [2, 60, 2, 60, 32, 60, 32, 60, 2, 30, 17, 'x']) }.to raise_error(TypeError)
  end

  it 'raises an error when the options block destroys the image' do
    image = described_class.new(20, 20)

    expect { image.distort(Magick::ScaleRotateTranslateDistortion, [0]) { image.destroy! } }.to raise_error(Magick::DestroyedImageError)
  end

  it 'raises an error when converting the points destroys the image' do
    image = described_class.new(20, 20)
    points = Object.new
    points.define_singleton_method(:to_a) { image.destroy! && [0] }

    expect { image.distort(Magick::ScaleRotateTranslateDistortion, points) }.to raise_error(Magick::DestroyedImageError)

    image = described_class.new(20, 20)
    point = Struct.new(:image) do
      def to_f
        image.destroy! && 0.0
      end
    end.new(image)

    expect { image.distort(Magick::ScaleRotateTranslateDistortion, [point]) }.to raise_error(Magick::DestroyedImageError)
  end

  it 'does not keep the options of the block on the image' do
    image = described_class.new(20, 10)
    plain = image.distort(Magick::ScaleRotateTranslateDistortion, [0], true)

    scaled = image.distort(Magick::ScaleRotateTranslateDistortion, [0], true) { |options| options.define('distort:scale', 2) }
    result = image.distort(Magick::ScaleRotateTranslateDistortion, [0], true)

    expect(scaled.columns).to eq(plain.columns * 2)
    expect(image.artifact('distort:scale')).to be(nil)
    expect(scaled.artifact('distort:scale')).to be(nil)
    expect([result.columns, result.rows]).to eq([plain.columns, plain.rows])
  end

  it 'raises an error from options.define when an option contains a null byte' do
    image = described_class.new(20, 10)

    expect { image.distort(Magick::ScaleRotateTranslateDistortion, [0]) { |options| options.define("distort:scale\0x", 2) } }
      .to raise_error(ArgumentError, 'string contains null byte')
  end

  # Regression: ImageMagick 6, and 7 before 7.1.2-39, return no image for a size of 0, and no exception. The call crashed with a block.
  it 'raises an error when a call with a block has no result' do
    image = described_class.new(10, 10)
    raise_expected_error = if imagemagick_version_at_least?('7.1.2-39')
                             raise_error(Magick::ImageMagickError, /DistortResizeImage/)
                           else
                             raise_error(RuntimeError, /failed to return a result/)
                           end

    expect { image.distort(Magick::ResizeDistortion, [0, 0]) { |options| options.define('distort:scale', 1) } }
      .to raise_expected_error
  end
end
