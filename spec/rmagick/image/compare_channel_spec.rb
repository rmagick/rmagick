# frozen_string_literal: true

require 'tmpdir'

RSpec.describe Magick::Image, "#compare_channel" do
  it "works" do
    image1 = described_class.read(IMAGES_DIR + '/Button_0.gif').first
    image2 = described_class.read(IMAGES_DIR + '/Button_1.gif').first

    Magick::MetricType.values do |metric|
      expect { image1.compare_channel(image2, metric) }.not_to raise_error
    end
    expect { image1.compare_channel(image2, 2) }.to raise_error(TypeError)
    expect { image1.compare_channel }.to raise_error(ArgumentError)

    expect { image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric, Magick::RedChannel) }.not_to raise_error
    expect { image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric, Magick::RedChannel, Magick::BlueChannel) }.not_to raise_error
    expect { image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric, 2) }.to raise_error(TypeError)
    expect { image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric, Magick::RedChannel, 2) }.to raise_error(TypeError)

    result = image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric)
    expect(result).to be_instance_of(Array)
    expect(result[0]).to be_instance_of(described_class)
    expect(result[1]).to be_instance_of(Float)

    image2.destroy!
    expect { image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric) }.to raise_error(Magick::DestroyedImageError)
  end

  it 'uses highlight_color and lowlight_color' do
    image1 = described_class.new(4, 4)
    image2 = image1.copy
    image2.pixel_color(0, 0, 'blue')

    diff, = image1.compare_channel(image2, Magick::MeanAbsoluteErrorMetric) do |options|
      options.highlight_color = 'lime'
      options.lowlight_color = Magick::Pixel.from_color('yellow')
    end
    expect(diff.pixel_color(0, 0)).to eq(Magick::Pixel.from_color('lime'))
    expect(diff.pixel_color(1, 1)).to eq(Magick::Pixel.from_color('yellow'))
  end

  it 'keeps the alpha of a pixel given as highlight_color' do
    image2 = described_class.new(4, 4)
    image2.pixel_color(0, 0, 'blue')
    translucent = Magick::Pixel.from_color('lime')
    translucent.alpha = Magick::QuantumRange / 2

    highlighted = [Magick::Pixel.from_color('lime'), translucent].map do |color|
      diff, = described_class.new(4, 4).compare_channel(image2, Magick::MeanAbsoluteErrorMetric) { |options| options.highlight_color = color }
      diff.pixel_color(0, 0)
    end
    expect(highlighted[1]).not_to eq(highlighted[0])
  end

  it 'accepts an ImageList argument' do
    image = described_class.new(20, 20)

    image_list = Magick::ImageList.new
    image_list.new_image(20, 20)
    expect { image.compare_channel(image_list, Magick::MeanAbsoluteErrorMetric) }.not_to raise_error
    expect { image.compare_channel(image_list, Magick::MeanAbsoluteErrorMetric, Magick::RedChannel) }.not_to raise_error
  end

  it 'raises an error when the options block destroys the image' do
    image = described_class.new(20, 20)

    expect { image.compare_channel(described_class.new(20, 20), Magick::MeanAbsoluteErrorMetric) { image.destroy! } }.to raise_error(Magick::DestroyedImageError)
  end

  it 'raises an error when getting the reference image destroys the image' do
    image = described_class.new(20, 20)
    reference = described_class.new(20, 20)
    image_list = Object.new
    image_list.define_singleton_method(:cur_image) { image.destroy! && reference }

    expect { image.compare_channel(image_list, Magick::MeanAbsoluteErrorMetric) }.to raise_error(Magick::DestroyedImageError)
  end

  it 'does not keep the options of the block on the image' do
    image = described_class.new(10, 10) { |options| options.background_color = 'red' }
    reference = described_class.new(10, 10) { |options| options.background_color = 'blue' }
    default, = image.compare_channel(reference, Magick::MeanAbsoluteErrorMetric)

    image.compare_channel(reference, Magick::MeanAbsoluteErrorMetric) { |options| options.highlight_color = 'lime' }
    difference, = image.compare_channel(reference, Magick::MeanAbsoluteErrorMetric)

    expect(image.artifact('compare:highlight-color')).to be(nil)
    expect(difference.pixel_color(5, 5)).to eq(default.pixel_color(5, 5))
  end

  it 'does not keep the options of the block on the result' do
    image = described_class.new(10, 10) { |options| options.background_color = 'red' }
    reference = described_class.new(10, 10) { |options| options.background_color = 'blue' }
    image.define('compare:highlight-color', 'yellow')

    difference, = image.compare_channel(reference, Magick::MeanAbsoluteErrorMetric) { |options| options.highlight_color = 'lime' }

    expect(difference.pixel_color(5, 5)).to eq(Magick::Pixel.from_color('lime'))
    expect(difference.artifact('compare:highlight-color')).to eq('yellow')
    expect(difference.artifact('highlight-color')).to be(nil)
  end

  it 'accepts a block on a frozen image' do
    image = described_class.new(10, 10) { |options| options.background_color = 'red' }.freeze
    reference = described_class.new(10, 10) { |options| options.background_color = 'blue' }

    difference, = image.compare_channel(reference, Magick::MeanAbsoluteErrorMetric) { |options| options.highlight_color = 'lime' }

    expect(difference.pixel_color(5, 5)).to eq(Magick::Pixel.from_color('lime'))
  end

  # Regression: ImageMagick returns no image for this pinged image, and no exception. The call crashed with a block.
  it 'raises an error when a call with a block has no result' do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'color.png')
      described_class.new(20, 20, Magick::GradientFill.new(0, 0, 20, 20, 'red', 'blue')).write(path)
      image = described_class.ping(path).first

      expect { image.compare_channel(image, Magick::MeanAbsoluteErrorMetric) { |options| options.highlight_color = 'red' } }
        .to raise_error(RuntimeError, /failed to return a result/)
    end
  end

  it 'returns a difference image that is not limited to the given channels' do
    image = described_class.new(4, 4) { |options| options.background_color = 'red' }
    reference = described_class.new(4, 4) { |options| options.background_color = 'blue' }

    difference, = image.compare_channel(reference, Magick::MeanAbsoluteErrorMetric, Magick::RedChannel)
    pixels = difference.export_pixels(0, 0, 1, 1, 'RGB')

    expect(difference.negate.export_pixels(0, 0, 1, 1, 'RGB')).to match(pixels.map { |value| be_within(1).of(Magick::QuantumRange - value) })
  end
end
