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

  # Regression: this returned a smaller or a transparent image.
  it 'gets the same pixels from a cropped image as from one without a page offset' do
    image = described_class.new(600, 60, Magick::GradientFill.new(0, 0, 600, 60, 'red', 'blue'))

    # The last one is resized after a part of it is cropped.
    [[[20, 10, 30, 36], [10, 10]], [[20, 10, 30, 36], [20, 36]], [[50, 20, 500, 10], [100, 100]]].each do |area, size|
      result = image.crop(*area).resize_to_fill(*size)

      expect([result.columns, result.rows]).to eq(size)
      expect(result.export_pixels).to eq(image.crop(*area, true).resize_to_fill(*size).export_pixels)
    end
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

  # Regression: 1080x20000 to 1920x1080 took 1.8 GB.
  it 'does not resize all of a large and tall image to pixels that it mostly crops' do
    sizes = []
    allow_any_instance_of(described_class).to receive(:resize!).and_wrap_original do |resize, columns, rows| # rubocop:disable RSpec/AnyInstance
      sizes << (columns * rows)
      resize.call(columns, rows)
    end

    # The scale is 3, and 2.5 with an odd number of rows.
    [[500, 9000, 1500, 500], [600, 12_001, 1500, 500]].each do |columns, rows, new_columns, new_rows|
      sizes.clear
      image = described_class.new(columns, rows).resize_to_fill(new_columns, new_rows)

      expect([image.columns, image.rows]).to eq([new_columns, new_rows])
      expect(sizes.max).to be <= 2 * new_columns * new_rows
    end
  end

  it 'scales the part of a tall image that it keeps like the whole image' do
    sizes = []
    allow_any_instance_of(described_class).to receive(:resize!).and_wrap_original do |resize, columns, rows| # rubocop:disable RSpec/AnyInstance
      sizes << (columns * rows)
      resize.call(columns, rows)
    end

    # The scale is 3.25, 0.25, 8, and a little less than 4. The pixels can move slightly in the last one.
    [
      [100, 2560, 325, 400, 0.0005],
      [100, 4000, 25, 4, 0.0005],
      [10, 100, 80, 8, 0.0005],
      [60, 1234, 239, 400, 0.005]
    ].each do |columns, rows, new_columns, new_rows, tolerance|
      stub_const("#{described_class}::MAX_CROPPED_PIXELS", 5 * new_columns * new_rows)
      image = described_class.new(columns, rows)
      image.import_pixels(0, 0, columns, rows, 'I', Array.new(columns * rows) { |i| (i * i % 251) * Magick::QuantumRange / 250 })
      whole = image.resize(new_columns, (rows * new_columns.fdiv(columns)).round)

      [Magick::NorthWestGravity, Magick::CenterGravity, Magick::SouthEastGravity].each do |gravity|
        expected = whole.crop(gravity, new_columns, new_rows, true)
        sizes.clear
        _, error = expected.compare_channel(image.resize_to_fill(new_columns, new_rows, gravity), Magick::MeanAbsoluteErrorMetric)
        expect(error).to be <= tolerance
        expect(sizes.max).to be < whole.columns * whole.rows / 2
      end
    end
  end
end
