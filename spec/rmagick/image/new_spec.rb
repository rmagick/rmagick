# frozen_string_literal: true

RSpec.describe Magick::Image, '#new' do
  it 'works Call yield when there is a block argument (issue 699)' do
    self_obj = nil
    yield_obj = nil

    described_class.new(20, 20) do |options|
      yield_obj = options
      self_obj = self
    end

    expect(yield_obj).to be_instance_of(Magick::Image::Info)
    expect(self_obj).to eq(self)
  end

  it 'sync Image::Info' do
    image = described_class.new(20, 20) do |options|
      options.colorspace = Magick::LabColorspace
    end
    expect(image.colorspace).to eq(Magick::LabColorspace)
  end

  it 'returns an image with no columns on ImageMagick 6', if: Gem::Version.new(Magick::IMAGEMAGICK_VERSION) < Gem::Version.new('7.0.0') do
    image = described_class.new(0, 5)

    expect(image.columns).to eq(0)
  end

  it 'raises an error when ImageMagick runs out of resources' do
    resources = %i[area memory map disk]
    limits = resources.to_h { |resource| [resource, Magick.limit_resource(resource, 0)] }

    expect { described_class.new(20, 20) }.to raise_error(Magick::ImageMagickError)
  ensure
    limits&.each { |resource, limit| Magick.limit_resource(resource, limit) }
  end

  it 'releases the image it held when it is called again' do
    image = described_class.new(1000, 1000)
    GC.start
    baseline = Magick.resource_usage(:memory)

    image.__send__(:initialize, 1000, 1000)

    expect(Magick.resource_usage(:memory)).to be <= baseline
  end

  it 'raises FrozenError when it is called again on a frozen image' do
    image = described_class.new(2, 2).freeze

    expect { image.__send__(:initialize, 5, 5) }.to raise_error(FrozenError)
    expect(image.columns).to eq(2)
  end

  # Free images full of a color, so that the next image of the same size gets their memory.
  def free_images(columns, rows)
    3.times do
      image = described_class.new(columns, rows)
      image.import_pixels(0, 0, columns, rows, 'RGB', [Magick::QuantumRange / 2] * (3 * columns * rows))
      image.destroy!
    end
  end

  # Regression: these pixels kept what was in the memory before, such as the pixels of another image.
  it 'makes the pixels that the fill does not write black' do
    transparent = described_class.new(10, 10) { |options| options.background_color = 'transparent' }
    writes_nothing = Class.new { def fill(image) = image }
    fills = [Magick::TextureFill.new(transparent), writes_nothing.new]
    blacks = {
      ['RGB', Magick::SRGBColorspace] => [0, 0, 0],
      ['CMYK', Magick::CMYKColorspace] => [0, 0, 0, Magick::QuantumRange]
    }

    fills.product(blacks.to_a) do |fill, ((map, colorspace), black)|
      pixels = Array.new(10) do
        free_images(50, 50)
        image = described_class.new(50, 50, fill) { |options| options.colorspace = colorspace }
        image.export_pixels(0, 0, 50, 50, map).each_slice(map.size).uniq
      end

      expect(pixels).to all(eq([black]))
    end
  end

  it 'sets the black channel to 0 for a GradientFill' do
    points = [[0, 0, 0, 0], [0, 0, 0, 200], [0, 0, 300, 0], [0, 0, 300, 200], [0, 0, 200, 300]]

    points.each do |x1, y1, x2, y2|
      fill = Magick::GradientFill.new(x1, y1, x2, y2, 'red', 'blue')
      image = described_class.new(300, 200, fill) { |options| options.colorspace = Magick::CMYKColorspace }

      expect(image.export_pixels(0, 0, 300, 200, 'K').uniq).to eq([0])
    end
  end
end
