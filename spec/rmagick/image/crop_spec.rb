# frozen_string_literal: true

RSpec.describe Magick::Image, '#crop' do
  it 'works' do
    image = described_class.new(20, 20)

    expect { image.crop }.to raise_error(ArgumentError)
    expect { image.crop(0, 0) }.to raise_error(ArgumentError)

    result = image.crop(0, 0, image.columns / 2, image.rows / 2)
    expect(result).to be_instance_of(described_class)
    expect(result).not_to be(image)

    # 3-argument form
    Magick::GravityType.values do |grav|
      expect { image.crop(grav, image.columns / 2, image.rows / 2) }.not_to raise_error
    end
    expect { image.crop(2, image.columns / 2, image.rows / 2) }.to raise_error(TypeError)
    expect { image.crop(Magick::NorthWestGravity, image.columns / 2, image.rows / 2, 2) }.to raise_error(TypeError)

    # 4-argument form
    expect { image.crop(0, 0, image.columns / 2, 'x') }.to raise_error(TypeError)
    expect { image.crop(0, 0, 'x', image.rows / 2) }.to raise_error(TypeError)
    expect { image.crop(0, 'x', image.columns / 2, image.rows / 2) }.to raise_error(TypeError)
    expect { image.crop('x', 0, image.columns / 2, image.rows / 2) }.to raise_error(TypeError)
    expect { image.crop(0, 0, image.columns / 2, image.rows / 2, 2) }.to raise_error(TypeError)

    # 5-argument form
    Magick::GravityType.values do |grav|
      expect { image.crop(grav, 0, 0, image.columns / 2, image.rows / 2) }.not_to raise_error
    end

    expect { image.crop(Magick::NorthWestGravity, 0, 0, image.columns / 2, image.rows / 2, 2) }.to raise_error(ArgumentError)
  end

  # Regression: the position was measured from the page, so this returned a
  # smaller part, or one transparent pixel.
  it 'measures from the sides of the image when it has a page offset and a gravity is given' do
    image = described_class.new(30, 36, Magick::GradientFill.new(0, 0, 30, 36, 'red', 'blue'))

    [[20, 10], [-12, -7]].each do |page_x, page_y|
      with_offset = image.copy
      with_offset.page = Magick::Rectangle.new(60, 60, page_x, page_y)

      [Magick::NorthWestGravity, Magick::CenterGravity, Magick::SouthEastGravity].each do |gravity|
        [[gravity, 10, 11], [gravity, 3, 4, 10, 11]].each do |args|
          expected = image.crop(*args)
          result = with_offset.crop(*args)

          expect([result.columns, result.rows]).to eq([10, 11])
          expect(result.export_pixels).to eq(expected.export_pixels)
          expect([result.page.x, result.page.y]).to eq([page_x + expected.page.x, page_y + expected.page.y])
        end
      end
    end
  end

  # Regression: this returned one transparent pixel or raised a RangeError,
  # except with NorthWestGravity.
  it 'returns the part inside of the image when the area is larger and a gravity is given' do
    image = described_class.new(20, 30, Magick::GradientFill.new(0, 0, 20, 30, 'red', 'blue'))

    Magick::GravityType.values do |gravity|
      expect(image.crop(gravity, 41, 50).export_pixels).to eq(image.export_pixels)
      expect(image.crop(gravity, 0, 0, 41, 50).export_pixels).to eq(image.export_pixels)
      expect(image.crop(gravity, 41, 10).export_pixels).to eq(image.crop(gravity, 20, 10).export_pixels)
      expect(image.crop(gravity, 10, 50).export_pixels).to eq(image.crop(gravity, 10, 30).export_pixels)
    end
  end
end
