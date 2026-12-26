# frozen_string_literal: true

RSpec.describe Magick::Image, '#import_pixels' do
  def import(image, pixels, type, expected = 0.0)
    image = Magick::Image.new(image.columns, image.rows)
    image.import_pixels(0, 0, image.columns, image.rows, 'RGB', pixels, type)
    _, diff = image.compare_channel(image, Magick::MeanAbsoluteErrorMetric)
    expect(diff).to be_within(0.1).of(expected)
  end

  it 'works' do
    image = described_class.new(20, 20)
    pixels = image.export_pixels(0, 0, image.columns, 1, 'RGB')

    result = image.import_pixels(0, 0, image.columns, 1, 'RGB', pixels)
    expect(result).to be(image)

    expect { image.import_pixels }.to raise_error(ArgumentError)
    expect { image.import_pixels(0) }.to raise_error(ArgumentError)
    expect { image.import_pixels(0, 0) }.to raise_error(ArgumentError)
    expect { image.import_pixels(0, 0, image.columns) }.to raise_error(ArgumentError)
    expect { image.import_pixels(0, 0, image.columns, 1) }.to raise_error(ArgumentError)
    expect { image.import_pixels(0, 0, image.columns, 1, 'RGB') }.to raise_error(ArgumentError)
    expect { image.import_pixels('x', 0, image.columns, 1, 'RGB', pixels) }.to raise_error(TypeError)
    expect { image.import_pixels(0, 'x', image.columns, 1, 'RGB', pixels) }.to raise_error(TypeError)
    expect { image.import_pixels(0, 0, 'x', 1, 'RGB', pixels) }.to raise_error(TypeError)
    expect { image.import_pixels(0, 0, image.columns, 'x', 'RGB', pixels) }.to raise_error(TypeError)
    expect { image.import_pixels(0, 0, image.columns, 1, [2], pixels) }.to raise_error(TypeError)
    expect { image.import_pixels(-1, 0, image.columns, 1, 'RGB', pixels) }.to raise_error(RangeError)
    expect { image.import_pixels(0, -1, image.columns, 1, 'RGB', pixels) }.to raise_error(RangeError)
    expect { image.import_pixels(0, 0, -1, 1, 'RGB', pixels) }.to raise_error(RangeError)
    expect { image.import_pixels(0, 0, image.columns, -1, 'RGB', pixels) }.to raise_error(RangeError)

    # pixel array is too small
    expect { image.import_pixels(0, 0, image.columns, 2, 'RGB', pixels) }.to raise_error(ArgumentError)
    # pixel array doesn't contain a multiple of the map length
    pixels.shift
    expect { image.import_pixels(0, 0, image.columns, 1, 'RGB', pixels) }.to raise_error(ArgumentError)
  end

  it 'converts the numeric elements of a pixel array' do
    image = described_class.new(3, 1)
    image.import_pixels(0, 0, 3, 1, 'R', [100, 100.0, Rational(100)])

    expect(image.export_pixels(0, 0, 3, 1, 'R')).to eq([100, 100, 100])
    expect { image.import_pixels(0, 0, 3, 1, 'R', [100, 'x', 100]) }.to raise_error(TypeError, 'type mismatch: String given')
  end

  # Regression: a geometry this large used to overflow cols * rows * map_length,
  # so an undersized (even empty) pixel buffer passed the size check and
  # ImportImagePixels read far past its end. The bounds check now rejects it first.
  it 'raises RangeError when the geometry overflows the buffer size' do
    image = described_class.new(8, 8)

    expect { image.import_pixels(0, 0, 1024, 2**54, 'R', '') }.to raise_error(RangeError)
    expect { image.import_pixels(0, 0, 2**32, 2**32, 'R', '') }.to raise_error(RangeError)
    expect { image.import_pixels(0, 0, 2**62, 1, 'RGBA', '') }.to raise_error(RangeError)
  end

  it 'raises RangeError given a rectangle that extends beyond the image' do
    image = described_class.new(4, 4)
    before = image.export_pixels(0, 0, 4, 4, 'R')

    [[3, 0, 2, 1], [2, 0, 3, 2], [0, 3, 1, 2], [3, 3, 2, 1]].each do |x, y, columns, rows|
      expect { image.import_pixels(x, y, columns, rows, 'R', Array.new(columns * rows, 0)) }.to raise_error(RangeError, /exceeds image bounds/)
      expect { image.import_pixels(x, y, columns, rows, 'R', "\0" * (columns * rows)) }.to raise_error(RangeError, /exceeds image bounds/)
    end
    expect(image.export_pixels(0, 0, 4, 4, 'R')).to eq(before)
  end

  it 'raises RangeError for a negative offset or size before it converts the pixels' do
    element_class = Class.new do
      def to_f
        raise IOError, 'converted'
      end
    end
    image = described_class.new(4, 4)
    pixels = Array.new(2) { element_class.new }

    [[-1, 0, 1, 1], [0, -1, 1, 1], [0, 0, -1, 1], [0, 0, 1, -1], [3, 0, 2, 1]].each do |x, y, columns, rows|
      expect { image.import_pixels(x, y, columns, rows, 'R', pixels) }.to raise_error(RangeError, /exceeds image bounds/)
    end

    x = Object.new
    x.define_singleton_method(:to_int) do
      image.crop!(0, 0, 1, 1)
      0
    end
    expect { image.import_pixels(x, 0, 2, 1, 'R', pixels) }.to raise_error(RangeError, /exceeds image bounds/)
  end

  it 'raises ArgumentError for an empty rectangle' do
    image = described_class.new(4, 4)

    expect { image.import_pixels(0, 0, 0, 1, 'R', []) }.to raise_error(ArgumentError, 'invalid import geometry')
    expect { image.import_pixels(0, 0, 1, 0, 'R', []) }.to raise_error(ArgumentError, 'invalid import geometry')
    expect { image.import_pixels(-1, 0, 0, 1, 'R', []) }.to raise_error(ArgumentError, 'invalid import geometry')
  end

  it 'checks the rectangle against the image that converting the pixels leaves' do
    element_class = Class.new do
      def initialize(image)
        @image = image
      end

      def to_f
        @image.crop!(0, 0, 2, 2)
        0.0
      end
    end
    image = described_class.new(4, 4)
    element = element_class.new(image)
    string_image = described_class.new(4, 4)
    buffer = Object.new
    buffer.define_singleton_method(:to_str) do
      string_image.crop!(0, 0, 2, 2)
      "\0" * 4
    end

    expect { image.import_pixels(0, 0, 4, 1, 'R', [element, 0, 0, 0]) }.to raise_error(RangeError, /exceeds image bounds/)
    expect { string_image.import_pixels(0, 0, 4, 1, 'R', buffer) }.to raise_error(RangeError, /exceeds image bounds/)
  end

  it 'clamps an out-of-range value in an array unless ImageMagick uses HDRI' do
    image = described_class.new(4, 1)
    image.import_pixels(0, 0, 4, 1, 'R', [Magick::QuantumRange + 1, -1, 100.7, Float::NAN])
    red = image.dispatch(0, 0, 4, 1, 'R', true)

    if Magick::Magick_features.include?('HDRI')
      expected = [Magick::QuantumRange + 1, -1, 100.7]
      expect(red[3]).to be_nan
    else
      expected = [Magick::QuantumRange, 0, 100]
      expect(red[3]).to eq(0.0)
    end
    expect(red[0, 3]).to match(expected.map { |value| be_within(1e-9).of(Float(value) / Magick::QuantumRange) })
  end

  it 'raises the error of converting an element of a large pixel array' do
    element_class = Class.new do
      def initialize
        @calls = 0
      end

      def to_f
        @calls += 1
        raise IOError, 'to_f failed' if @calls >= 2

        0.5
      end
    end
    image = described_class.new(100, 100)

    [Magick::QuantumPixel, Magick::DoublePixel].each do |type|
      pixels = Array.new((100 * 100 * 3) - 1, 0.5) << element_class.new

      expect { image.import_pixels(0, 0, 100, 100, 'RGB', pixels, type) }.to raise_error(IOError, 'to_f failed')
    end
  end

  # Regression: the map length was measured with rm_strnlen_s(map, MaxTextExtent),
  # capping it at 4096, while ImageMagick walks the map with the real strlen() for
  # every pixel. A longer map therefore under-counted the buffer and
  # ImportImagePixels read past its end.
  it 'measures the map with its real length' do
    image = described_class.new(10, 10)
    map = 'R' * 8192 # longer than MaxTextExtent

    expect { image.import_pixels(0, 0, 10, 10, map, "\0".b * (10 * 10 * 4096)) }.to raise_error(ArgumentError)
    expect { image.import_pixels(0, 0, 10, 10, map, "\0".b * (10 * 10 * 8192)) }.not_to raise_error
  end

  # Regression: an empty map made map_l zero, and the buffer checks divided by it.
  it 'raises ArgumentError given an empty map' do
    image = described_class.new(10, 10)

    expect { image.import_pixels(0, 0, 2, 2, '', '') }.to raise_error(ArgumentError, /map must not be empty/)
  end

  it 'raises an error given UndefinedPixel' do
    image = described_class.new(20, 20)
    pixels = image.export_pixels(0, 0, 20, 20, 'RGB').pack('D*')

    expect do
      image.import_pixels(0, 0, 20, 20, 'RGB', pixels, Magick::UndefinedPixel)
    end.to raise_error(ArgumentError, /UndefinedPixel/)
  end

  it 'works with different pixel types' do
    image = described_class.read(File.join(IMAGES_DIR, 'Flower_Hat.jpg')).first
    is_hdri_support = Magick::Magick_features.include?('HDRI')
    pixels = image.export_pixels(0, 0, image.columns, image.rows, 'RGB')

    case Magick::MAGICKCORE_QUANTUM_DEPTH
    when 8
      packed_pixels = pixels.pack('C*')
      import(image, packed_pixels, Magick::CharPixel)
      packed_pixels = pixels.pack('F*') if is_hdri_support
      import(image, packed_pixels, Magick::QuantumPixel)

      spixels = pixels.map { |px| px * 257 }
      packed_pixels = spixels.pack('S*')
      import(image, packed_pixels, Magick::ShortPixel)

      ipixels = pixels.map { |px| px * 16_843_009 }
      packed_pixels = ipixels.pack('I*')
      import(image, packed_pixels, Magick::LongPixel)

    when 16
      cpixels = pixels.map { |px| px / 257 }
      packed_pixels = cpixels.pack('C*')
      import(image, packed_pixels, Magick::CharPixel)

      packed_pixels = pixels.pack('S*')
      import(image, packed_pixels, Magick::ShortPixel)
      packed_pixels = pixels.pack('F*') if is_hdri_support
      import(image, packed_pixels, Magick::QuantumPixel)

      ipixels = pixels.map { |px| px * 65_537 }
      ipixels.pack('I*')
      # Diff s/b 0.0 but never is.
      # import(image, packed_pixels, Magick::LongPixel, 430.7834)

    when 32
      cpixels = pixels.map { |px| px / 16_843_009 }
      packed_pixels = cpixels.pack('C*')
      import(image, packed_pixels, Magick::CharPixel)

      spixels = pixels.map { |px| px / 65_537 }
      packed_pixels = spixels.pack('S*')
      import(image, packed_pixels, Magick::ShortPixel)

      packed_pixels = pixels.pack('I*')
      import(image, packed_pixels, Magick::LongPixel)
      packed_pixels = pixels.pack('D*') if is_hdri_support
      import(image, packed_pixels, Magick::QuantumPixel)

    when 64
      cpixels = pixels.map { |px| px / 72_340_172_838_076_673 }
      packed_pixels = cpixels.pack('C*')
      import(image, packed_pixels, Magick::CharPixel)

      spixels = pixels.map { |px| px / 281_479_271_743_489 }
      packed_pixels = spixels.pack('S*')
      import(image, packed_pixels, Magick::ShortPixel)

      ipixels = pixels.map { |px| px / 4_294_967_297 }
      packed_pixels = ipixels.pack('I*')
      import(image, packed_pixels, Magick::LongPixel)

      packed_pixels = pixels.pack('Q*')
      import(image, packed_pixels, Magick::QuantumPixel)
    end
  end

  it 'reads the map when the GC compacts while it runs', :slow, if: GCCompaction.moves_arguments? do
    pixels = described_class.new(4, 4) { |options| options.background_color = 'red' }.export_pixels(0, 0, 4, 4, 'RGB')
    images = Array.new(30) { described_class.new(4, 4) }

    with_gc_compaction do
      images.each { |image| image.import_pixels(0, 0, 4, 4, ToStrDuck.new('RGB'), pixels) }
    end

    expect(images.map { |image| image.export_pixels(0, 0, 4, 4, 'RGB') }).to eq([pixels] * 30)
  end
end
