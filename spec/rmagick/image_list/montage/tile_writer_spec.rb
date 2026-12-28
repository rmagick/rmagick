# frozen_string_literal: true

RSpec.describe Magick::ImageList::Montage, '#tile=' do
  it 'works' do
    montage = described_class.new

    expect { montage.tile = '4x9' }.not_to raise_error
    expect { montage.tile = Magick::Geometry.new(4, 9) }.not_to raise_error
  end

  it 'accepts up to 1000000 tiles' do
    montage = described_class.new

    ['1000x1000', '1000000x1', '1x1000000', '1000000x', '1000000', 'x1000000', '1000%'].each do |tile|
      expect { montage.tile = tile }.not_to raise_error
    end
  end

  # Regression: a huge number of tiles crashed the process or never returned.
  it 'raises an error if there are more than 1000000 tiles' do
    montage = described_class.new

    [
      '1001x1000',
      '1000x1001',
      '1000001',
      '1000001x',
      'x1000001',
      '1001%',
      '1e9',
      '1000000000x1000000000',
      '4294967296x4294967296',
      Magick::Geometry.new(4_294_967_296, 4_294_967_296)
    ].each do |tile|
      expect { montage.tile = tile }.to raise_error(ArgumentError, "tile must not have more than 1000000 tiles (#{tile} given)")
    end
  end

  # Regression: ImageMagick parses the string for each row, which took minutes for a long string.
  it 'raises an error if the string is longer than 100 bytes' do
    montage = described_class.new

    expect { montage.tile = "#{' ' * 97}4x9" }.not_to raise_error
    expect { montage.tile = "#{' ' * 98}4x9" }.to raise_error(ArgumentError, 'tile must not be longer than 100 bytes (101 bytes given)')
  end

  it 'keeps the previous tile if it raises an error' do
    image_list = Magick::ImageList.new
    4.times { image_list.new_image(1, 1) }

    montage = image_list.montage do |options|
      options.geometry = '+0+0'
      options.tile = '4x1'
      expect { options.tile = '1001x1000' }.to raise_error(ArgumentError)
    end

    expect([montage.length, montage.first.columns, montage.first.rows]).to eq([1, 4, 1])
  end
end
