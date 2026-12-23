# frozen_string_literal: true

RSpec.describe Magick::Image, '#pixel_color' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.pixel_color(0, 0)
    expect(result).to be_instance_of(Magick::Pixel)

    result = image.pixel_color(0, 0)
    expect(result.to_color).to eq('#FFFFFFFFFFFF')
    result = image.pixel_color(0, 0, 'red')
    expect(result.to_color).to eq('#FFFFFFFFFFFF')
    result = image.pixel_color(0, 0)
    expect(result.to_color).to eq('#FFFF00000000')

    blue = Magick::Pixel.new(0, 0, Magick::QuantumRange)
    expect { image.pixel_color(0, 0, blue) }.not_to raise_error
    # If args are out-of-bounds return the background color
    image = described_class.new(10, 10) { |options| options.background_color = 'blue' }
    expect(image.pixel_color(50, 50).to_color).to eq('#00000000FFFF')

    image.class_type = Magick::PseudoClass
    result = image.pixel_color(0, 0, 'red')
    expect(result.to_color).to eq('#00000000FFFF')
  end

  it 'get/set CYMK color' do
    image = described_class.new(20, 30) { |options| options.quality = 100 }
    image.colorspace = Magick::CMYKColorspace

    pixel = Magick::Pixel.new
    pixel.cyan    = 49  * 257
    pixel.magenta = 181 * 257
    pixel.yellow  = 1   * 257
    pixel.black   = 183 * 257

    image.pixel_color(15, 20, pixel)

    temp_file_path = File.join(Dir.tmpdir, 'rmagick_pixel_color.jpg')
    image.write(temp_file_path)

    image2 = described_class.read(temp_file_path).first
    pixel = image2.pixel_color(15, 20)

    expect(pixel.cyan).to    equal(49  * 257)
    expect(pixel.magenta).to equal(181 * 257)
    expect(pixel.yellow).to  equal(1   * 257)
    expect(pixel.black).to   equal(183 * 257)

    File.delete(temp_file_path)
  end

  it 'converts a color name to CMYK for a CMYK image' do
    image = described_class.new(2, 1) { |options| options.depth = 8 }
    image.colorspace = Magick::CMYKColorspace

    image.pixel_color(0, 0, 'red')
    image.pixel_color(1, 0, 'cmyk(0,255,255,0)')

    expect(image.to_color(image.pixel_color(0, 0))).to eq('#00FFFF00')
    expect(image.to_color(image.pixel_color(1, 0))).to eq('#00FFFF00')
  end

  it 'converts a CMYK color name to RGB for an RGB image' do
    image = described_class.new(1, 1) { |options| options.depth = 8 }

    image.pixel_color(0, 0, 'cmyk(0,255,255,0)')

    expect(image.to_color(image.pixel_color(0, 0))).to eq('red')
  end

  it 'keeps the values of a CMYK color name for a CMYK image' do
    image = described_class.new(1, 1) { |options| options.depth = 8 }
    image.colorspace = Magick::CMYKColorspace

    image.pixel_color(0, 0, 'cmyk(25,50,75,100)')

    expect(image.to_color(image.pixel_color(0, 0))).to eq('#19324B64')
  end

  it 'reads a negative value of an HDRI image' do
    image = described_class.new(1, 1)
    image.pixel_color(0, 0, Magick::Pixel.new(-Magick::QuantumRange, 0, 0))
    expected = Magick::Magick_features.include?('HDRI') ? -Magick::QuantumRange : 0

    expect(image.pixel_color(0, 0).red).to eq(expected)
    expect(image.pixel_color(0, 0, 'white').red).to eq(expected)
  end

  it 'returns the background color when the offset of the pixel overflows' do
    image = described_class.new(2, 2) { |options| options.background_color = 'red' }
    image = image.colorize(1.0, 1.0, 1.0, 'blue')
    long_is_32bit = [0].pack('l!').bytesize < 8

    [[0, 2**62], [0, -(2**62) - 1], [2**62, 2**62]].each do |x, y|
      if long_is_32bit
        expect { image.pixel_color(x, y) }.to raise_error(RangeError)
      else
        expect(image.pixel_color(x, y)).to eq(Magick::Pixel.from_color('red'))
      end
    end
  end

  it 'returns 0 for black of a palette image' do
    image = described_class.new(2, 1)
    image.pixel_color(1, 0, 'blue')
    image = described_class.from_blob(image.to_blob { |info| info.format = 'GIF' }).first

    expect(image.class_type).to eq(Magick::PseudoClass)
    expect([image.pixel_color(0, 0), image.pixel_color(1, 0)].map(&:black)).to eq([0, 0])
  end

  it 'returns 0 for black of a CMYK palette image' do
    image = described_class.new(2, 1)
    image.pixel_color(1, 0, 'blue')
    image.colorspace = Magick::CMYKColorspace
    image = image.quantize(2, Magick::CMYKColorspace)

    expect(image.class_type).to eq(Magick::PseudoClass)
    expect([image.pixel_color(0, 0), image.pixel_color(1, 0)].map(&:black)).to eq([0, 0])
  end

  it 'returns 0 for black of an RGB image' do
    image = described_class.new(2, 1)

    expect([image.pixel_color(0, 0), image.pixel_color(1, 0)].map(&:black)).to eq([0, 0])
  end

  it 'returns black of the replaced pixel of a CMYK image' do
    image = described_class.new(1, 1) { |options| options.background_color = 'black' }
    image.colorspace = Magick::CMYKColorspace

    expect(image.pixel_color(0, 0, 'white').black).to eq(Magick::QuantumRange)
  end

  # Regression: ImageMagick 6 keeps indexes that the colormap does not have, and memory outside of it was read.
  # ImageMagick before 6.9.12-65 and 7.1.0-50 cannot read this image.
  it 'returns the colors of a 1-bit TGA image with a colormap', if: imagemagick_version_at_least?(Magick::IMAGEMAGICK_VERSION.start_with?('6.') ? '6.9.12-65' : '7.1.0-50') do
    header = [0, 1, 1, 0, 2, 24, 0, 0, 7, 1, 1, 0x20].pack('CCCvvCvvvvCC')
    colormap = [0, 128, 255, 255, 128, 0].pack('C6')
    image = described_class.from_blob(header + colormap + [0b00000010].pack('C')) { |options| options.format = 'TGA' }.first

    colors = Array.new(7) { |x| image.pixel_color(x, 0).to_color(Magick::AllCompliance, false, 8, true) }

    orange = '#FF8000'
    blue = '#0080FF'
    expect(colors).to eq([orange, orange, orange, orange, orange, orange, blue])
  end

  # Regression: ImageMagick 6 crashed because the image has no colormap.
  it 'returns a color of a pinged palette image' do
    Tempfile.create(['palette', '.tga'], binmode: true) do |file|
      file.write([0, 1, 1, 0, 2, 24, 0, 0, 1, 1, 8, 0x20].pack('CCCvvCvvvvCC'), [0, 128, 255, 255, 128, 0, 1].pack('C7'))
      file.flush
      image = described_class.ping(file.path).first
      image.class_type = Magick::PseudoClass

      expect(image.pixel_color(0, 0).to_color(Magick::AllCompliance, false, 8, true)).to eq('#000000')
    end
  end
end
