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
