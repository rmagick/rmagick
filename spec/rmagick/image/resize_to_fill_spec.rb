# frozen_string_literal: true

RSpec.describe Magick::Image, '#resize_to_fill' do
  it 'does not change image when using the same dimensions' do
    image = described_class.new(20, 20)

    changed = image.resize_to_fill(image.columns, image.rows)
    expect(changed.columns).to eq(image.columns)
    expect(changed.rows).to eq(image.rows)
    expect(image).not_to be(changed)
  end

  it 'resizes to the given dimensions' do
    image = described_class.new(200, 250)

    image.resize_to_fill!(100, 100)
    expect(image.columns).to eq(100)
    expect(image.rows).to eq(100)

    image = described_class.new(200, 250)
    changed = image.resize_to_fill(300, 100)
    expect(changed.columns).to eq(300)
    expect(changed.rows).to eq(100)

    image = described_class.new(200, 250)
    changed = image.resize_to_fill(100, 300)
    expect(changed.columns).to eq(100)
    expect(changed.rows).to eq(300)

    image = described_class.new(200, 250)
    changed = image.resize_to_fill(300, 350)
    expect(changed.columns).to eq(300)
    expect(changed.rows).to eq(350)

    image = described_class.new(200, 250)
    changed = image.resize_to_fill(20, 400)
    expect(changed.columns).to eq(20)
    expect(changed.rows).to eq(400)

    image = described_class.new(200, 250)
    changed = image.resize_to_fill(3000, 400)
    expect(changed.columns).to eq(3000)
    expect(changed.rows).to eq(400)
  end

  it 'squares the image when given only one argument' do
    image = described_class.new(20, 20)

    changed = image.resize_to_fill(100)
    expect(changed.columns).to eq(100)
    expect(changed.rows).to eq(100)
  end

  # Regression: the whole image was enlarged before it was cropped, so a PNG of
  # 1x1000 pixels took 2 GB and half a minute to become 400x400.
  it 'does not enlarge a long and thin image to more than 10 times the pixels of the result' do
    sizes = []
    allow_any_instance_of(described_class).to receive(:resize!).and_wrap_original do |resize, columns, rows| # rubocop:disable RSpec/AnyInstance
      sizes << (columns * rows)
      resize.call(columns, rows)
    end

    [[40, 40], [400, 40]].each do |columns, rows|
      image = described_class.new(1, 300).resize_to_fill(columns, rows)

      expect([image.columns, image.rows]).to eq([columns, rows])
      expect(sizes.max).to be <= 10 * columns * rows
    end
  end

  it 'gets about the same pixels from a long and thin image as from all of it enlarged' do
    tall = described_class.new(4, 301)
    [4, 148, 153, 296].each { |y| 4.times { |x| tall.pixel_color(x, y, 'black') } }
    wide = tall.rotate(90)

    [[40, 3010, 40], [62, 4666, 40], [100, 7525, 2]].each do |short, long, target|
      [Magick::NorthWestGravity, Magick::CenterGravity, Magick::SouthEastGravity].each do |gravity|
        [
          [tall.resize(short, long).crop(gravity, short, target, true), tall.resize_to_fill(short, target, gravity)],
          [wide.resize(long, short).crop(gravity, target, short, true), wide.resize_to_fill(target, short, gravity)]
        ].each do |expected, result|
          expected_pixels = expected.export_pixels
          differences = result.export_pixels.each_with_index.map { |pixel, i| (pixel - expected_pixels[i]).abs }
          expect(differences.max).to be <= Magick::QuantumRange * 0.01
        end
      end
    end
  end
end
