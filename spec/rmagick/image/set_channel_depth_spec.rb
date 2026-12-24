# frozen_string_literal: true

RSpec.describe Magick::Image, '#set_channel_depth' do
  it 'works' do
    image = described_class.new(20, 20)

    Magick::ChannelType.values do |ch|
      expect { image.set_channel_depth(ch, 8) }.not_to raise_error
    end
  end

  it 'raises an error for a depth that would read or write out of bounds when the image is written' do
    image = described_class.new(20, 20)

    expect { image.set_channel_depth(Magick::AllChannels, 1) }.not_to raise_error
    expect { image.set_channel_depth(Magick::AllChannels, 64) }.not_to raise_error
    expect { image.set_channel_depth(Magick::AllChannels, 0) }.to raise_error(ArgumentError)
    expect { image.set_channel_depth(Magick::AllChannels, 65) }.to raise_error(ArgumentError)
    expect { image.set_channel_depth(Magick::AllChannels, -1) }.to raise_error(ArgumentError)
  end

  it 'raises an error when the conversion of the depth freezes the image' do
    image = described_class.new(20, 20)
    depth = Struct.new(:image) do
      def to_int
        image.freeze
        0
      end
    end

    expect { image.set_channel_depth(Magick::AllChannels, depth.new(image)) }.to raise_error(FrozenError)
  end
end
