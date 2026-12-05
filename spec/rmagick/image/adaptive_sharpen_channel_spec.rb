# frozen_string_literal: true

RSpec.describe Magick::Image, "#adaptive_sharpen_channel" do
  it "works" do
    image = described_class.new(20, 20)

    result = image.adaptive_sharpen_channel
    expect(result).to be_instance_of(described_class)

    expect { image.adaptive_sharpen_channel(2) }.not_to raise_error
    expect { image.adaptive_sharpen_channel(3, 2) }.not_to raise_error
    expect { image.adaptive_sharpen_channel(3, 2, Magick::RedChannel) }.not_to raise_error
    expect { image.adaptive_sharpen_channel(3, 2, Magick::RedChannel, Magick::BlueChannel) }.not_to raise_error
    expect { image.adaptive_sharpen_channel(3, 0) }.to raise_error(ArgumentError)
    expect { image.adaptive_sharpen_channel(3, Float::NAN) }.to raise_error(ArgumentError, 'sigma must be finite')
    expect { image.adaptive_sharpen_channel(3, Float::INFINITY) }.to raise_error(ArgumentError, 'sigma must be finite')
    expect { image.adaptive_sharpen_channel(3, 1e154) }.to raise_error(ArgumentError, 'sigma must be between -1e153 and 1e153')
    expect { image.adaptive_sharpen_channel(3, 2, 2) }.to raise_error(TypeError)
  end
end
