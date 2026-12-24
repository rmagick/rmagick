# frozen_string_literal: true

RSpec.describe Magick::Image, '#wet_floor' do
  it 'works' do
    image = described_class.new(20, 20)

    expect(image.wet_floor).to be_instance_of(described_class)
    expect { image.wet_floor(0.0) }.not_to raise_error
    expect { image.wet_floor(0.5) }.not_to raise_error
    expect { image.wet_floor(0.5, 10) }.not_to raise_error
    expect { image.wet_floor(0.5, 0.0) }.not_to raise_error

    expect { image.wet_floor(2.0) }.to raise_error(ArgumentError)
    expect { image.wet_floor(-2.0) }.to raise_error(ArgumentError)
    expect { image.wet_floor(0.5, -1.0) }.to raise_error(ArgumentError)
    expect { image.wet_floor(0.5, 10, 0.5) }.to raise_error(ArgumentError)
  end

  # Regression: the offset that a crop, trim or rotate leaves on the page was ignored, and the call raised an error.
  it 'works for an image with an offset on the page' do
    image = described_class.new(60, 60, Magick::GradientFill.new(0, 0, 60, 60, 'red', 'blue'))

    result = image.crop(20, 10, 30, 36).wet_floor

    expect(result.columns).to eq(30)
    expect(result.rows).to eq(12)
    expect(result).to eq(image.crop(20, 10, 30, 36, true).wet_floor)
    expect(result.page).to eq(Magick::Rectangle.new(60, 60, 20, 14))
  end

  # Regression: the number of rows was rounded down to 0, and the result had the size of the image.
  it 'returns at least one row for a large rate' do
    result = described_class.new(20, 20).wet_floor(0.5, 10)

    expect(result.columns).to eq(20)
    expect(result.rows).to eq(1)
    expect(result.pixel_color(0, 0).alpha).to be_within(1).of(Magick::QuantumRange / 2)
  end

  # Regression: FlipImage returns no image for most of the pinged images, and no exception. This call crashed.
  it 'raises an error for a pinged image' do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'color.png')
      described_class.new(20, 20, Magick::GradientFill.new(0, 0, 20, 20, 'red', 'blue')).write(path)
      image = described_class.ping(path).first

      expect { image.wet_floor }.to raise_error(RuntimeError, /failed to return a result/)
    end
  end
end
