# frozen_string_literal: true

describe Magick::Image, '#liquid_rescale' do
  it 'works' do
    image = described_class.new(20, 20)

    begin
      image.liquid_rescale(15, 15)
    rescue NotImplementedError
      puts 'liquid_rescale not implemented.'
      return
    end

    result = image.liquid_rescale(15, 15)
    expect(result.columns).to eq(15)
    expect(result.rows).to eq(15)

    expect { image.liquid_rescale(15, 15, 0, 0) }.not_to raise_error
    expect { image.liquid_rescale(15) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, 0, 0, 0) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale([], 15) }.to raise_error(TypeError)
    expect { image.liquid_rescale(15, []) }.to raise_error(TypeError)
    expect { image.liquid_rescale(15, 15, []) }.to raise_error(TypeError)
    expect { image.liquid_rescale(15, 15, 0, []) }.to raise_error(TypeError)
  end

  it 'raises an error for a delta_x or rigidity that would read or write out of bounds' do
    image = described_class.new(30, 20)

    expect { image.liquid_rescale(15, 15, 30) }.not_to raise_error
    expect { image.liquid_rescale(15, 15, 31) }.to raise_error(ArgumentError)
    expect { described_class.new(20, 30).liquid_rescale(15, 15, 30) }.not_to raise_error
    expect { described_class.new(20, 30).liquid_rescale(15, 15, 31) }.to raise_error(ArgumentError)
    expect { described_class.new(10, 10).liquid_rescale(30, 10, 30) }.not_to raise_error
    expect { described_class.new(10, 10).liquid_rescale(10, 30, 30) }.not_to raise_error
    expect { described_class.new(10, 10).liquid_rescale(30, 10, 31) }.to raise_error(ArgumentError)
    expect { described_class.new(10, 10).liquid_rescale(10, 30, 31) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, -1) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, Float::NAN) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, Float::INFINITY) }.to raise_error(ArgumentError)

    expect { image.liquid_rescale(15, 15, 1, -5) }.not_to raise_error
    expect { image.liquid_rescale(15, 15, 1, 3.4e38) }.not_to raise_error
    expect { image.liquid_rescale(15, 15, 1, Float::NAN) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, 1, Float::INFINITY) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, 1, -Float::INFINITY) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, 1, Float::MAX) }.to raise_error(ArgumentError)
    expect { image.liquid_rescale(15, 15, 1, -Float::MAX) }.to raise_error(ArgumentError)
  end

  it 'raises an error for a size that does not fit in an int' do
    image = described_class.new(20, 20)

    expect { image.liquid_rescale(-1, 15) }.to raise_error(ArgumentError, /columns and rows/)
    expect { image.liquid_rescale(15, -1) }.to raise_error(ArgumentError, /columns and rows/)
    expect { image.liquid_rescale(2**31, 15) }.to raise_error(ArgumentError, /columns and rows/)
    expect { image.liquid_rescale(15, 2**31) }.to raise_error(ArgumentError, /columns and rows/)
    # RangeError if a long has 32 bits, as on Windows.
    expect { image.liquid_rescale((2**32) + 15, 15) }.to raise_error(an_instance_of(ArgumentError).or(an_instance_of(RangeError)))
  end

  # Regression: the process crashed.
  it 'resizes an image of one column or row' do
    [[1, 1], [1, 20], [20, 1]].each do |columns, rows|
      image = described_class.new(columns, rows, Magick::GradientFill.new(0, 0, columns, rows, 'red', 'blue'))

      expect(image.liquid_rescale(10, 15)).to eq(image.resize(10, 15))
    end
  end

  context 'with HDRI pixels', if: Magick::Magick_version.start_with?('ImageMagick 7') && Magick::Magick_features.include?('HDRI') do
    def build_hdri_image(map, pixels)
      image = described_class.new(20, 20)
      image.colorspace = Magick::CMYKColorspace if map.start_with?('CMYK')
      image.alpha(Magick::ActivateAlphaChannel) if map.end_with?('A')
      image.import_pixels(0, 0, 20, 20, map, pixels.flatten.pack('d*'), Magick::DoublePixel)
    end

    def build_image_with_pixel(map, pixel)
      pixels = Array.new(20 * 20, [0.5] * map.size)
      pixels[210] = pixel
      build_hdri_image(map, pixels)
    end

    it 'raises an error for a pixel value that is too large' do
      image = build_image_with_pixel('RGB', [1e12] * 3)

      expect { image.liquid_rescale(15, 20) }.to raise_error(Magick::ImageMagickError, /too large/)
      expect { image.liquid_rescale(20, 15) }.to raise_error(Magick::ImageMagickError, /too large/)
      expect { image.liquid_rescale(20, 20) }.not_to raise_error
      expect { build_image_with_pixel('RGB', [Float::INFINITY] * 3).liquid_rescale(15, 20) }.to raise_error(Magick::ImageMagickError, /too large/)
      expect { build_image_with_pixel('RGBA', [1e12, 1e12, 1e12, 0.5]).liquid_rescale(15, 20) }.to raise_error(Magick::ImageMagickError, /too large/)
    end

    it 'raises an error for NaN' do
      image = build_hdri_image('RGB', Array.new(20 * 20) { |i| [i % 20 == 19 ? 0.5 : Float::INFINITY, 0.5, 0.5] })
      image = image.negate.blend(image, 0.5, 0.5)

      expect(image.export_pixels_to_str(0, 0, 1, 1, 'R', Magick::DoublePixel).unpack1('d')).to be_nan
      expect { image.liquid_rescale(15, 20) }.to raise_error(Magick::ImageMagickError, /too large/)
    end

    it 'raises an error for large values that cancel each other out' do
      rgb = Array.new(20 * 20) { |i| i.even? ? [2e25, -1e25, -1e25] : [3e24, -3e24, 0] }
      cmyka = Array.new(20 * 20) { |i| [i.even? ? 1e25 : 0, i.even? ? -1e25 : 0, 0, -1e12, 1] }

      expect { build_hdri_image('RGB', rgb).liquid_rescale(39, 15) }.to raise_error(Magick::ImageMagickError, /too large/)
      expect { build_hdri_image('CMYKA', cmyka).liquid_rescale(15, 20) }.to raise_error(Magick::ImageMagickError, /too large/)
    end

    it 'accepts a bright pixel, and a large value of a transparent pixel' do
      expect { build_image_with_pixel('RGB', [1e8] * 3).liquid_rescale(15, 20) }.not_to raise_error
      expect { build_image_with_pixel('RGBA', [-1e12, 0, 0, 1e-12]).liquid_rescale(15, 15) }.not_to raise_error
    end
  end

  it 'reads the image again after the arguments destroy it' do
    image = described_class.new(20, 20)
    delta_x = Struct.new(:image) do
      def to_f
        image.destroy!
        100.0
      end
    end

    expect { image.liquid_rescale(15, 15, delta_x.new(image)) }.to raise_error(Magick::DestroyedImageError)
  end
end
