# frozen_string_literal: true

RSpec.describe Magick::RVG::Image do
  def draw(image, size, align, meet_or_slice)
    Magick::RVG.new(size + 20, size + 20) do |canvas|
      canvas.background_fill = 'white'
      canvas.image(image, size, size, 10, 10).preserve_aspect_ratio(align, meet_or_slice)
    end.draw
  end

  # Regression: the whole image was scaled before it was clipped, so an image of
  # 1x1000 pixels took gigabytes, or raised an error since ImageMagick 7.1.2-38.
  it "does not scale all of a long and thin image with 'slice'" do
    pixels = nil
    allow_any_instance_of(Magick::Draw).to receive(:composite).and_wrap_original do |composite, x, y, width, height, *rest| # rubocop:disable RSpec/AnyInstance
      pixels = width * height
      composite.call(x, y, width, height, *rest)
    end
    image = Magick::Image.new(1, 1000) { |options| options.background_color = 'red' }

    result = draw(image, 400, 'xMidYMin', 'slice')

    expect(result.pixel_color(210, 210).to_color).to eq(Magick::Pixel.from_color('red').to_color)
    expect(pixels).to be <= 10 * 400 * 400
  end

  it "draws the same part of a long and thin image as from all of it scaled with 'slice'" do
    tall = Magick::Image.new(2, 600)
    tall.import_pixels(0, 0, 2, 600, 'I', Array.new(1200) { |i| (i * 37 % 256) * Magick::QuantumRange / 255 })
    wide = tall.rotate(90)
    scaled_tall = tall.resize(100, 30_000)
    scaled_wide = wide.resize(30_000, 100)
    offsets = { Min: 0, Mid: 14_950, Max: 29_900 }

    offsets.to_a.product(offsets.to_a).each do |(x_align, x), (y_align, y)|
      [
        [tall, scaled_tall.export_pixels(0, y, 100, 100, 'I')],
        [wide, scaled_wide.export_pixels(x, 0, 100, 100, 'I')]
      ].each do |image, expected|
        result = draw(image, 100, "x#{x_align}Y#{y_align}", 'slice')

        differences = result.export_pixels(10, 10, 100, 100, 'I').each_with_index.map { |pixel, i| (pixel - expected[i]).abs }
        expect(differences.max).to be <= Magick::QuantumRange * 0.01
        expect(result.export_pixels(0, 0, 120, 10, 'I')).to all(eq(Magick::QuantumRange))
        expect(result.export_pixels(0, 0, 10, 120, 'I')).to all(eq(Magick::QuantumRange))
      end
    end
  end

  # Regression: ImageMagick rounded the width or the height to 0, and raised an error.
  it "draws a long and thin image with 'meet'" do
    tall = Magick::Image.new(1, 250) { |options| options.background_color = 'red' }
    wide = Magick::Image.new(250, 1) { |options| options.background_color = 'red' }

    { Min: 10, Mid: 59, Max: 109 }.each do |align, position|
      row = draw(tall, 100, "x#{align}Y#{align}", 'meet').export_pixels(0, 60, 120, 1, 'G')
      column = draw(wide, 100, "x#{align}Y#{align}", 'meet').export_pixels(60, 0, 1, 120, 'G')

      [row, column].each do |pixels|
        red = pixels.each_index.select { |i| pixels[i].zero? }
        expect(red).to include(position)
        expect(red.length).to be <= 2
      end
    end
  end

  # Regression: ImageMagick ignored a size of 0.5 or less, and drew the image in its own size.
  it 'does not draw the image in its own size in a viewport smaller than a pixel' do
    image = Magick::Image.new(50, 50) { |options| options.background_color = 'red' }

    [0.3, 0.5, 0.5000005].product(%w[xMinYMin xMidYMid xMaxYMax]).each do |size, align|
      result = draw(image, size, align, 'meet')

      expect(result.pixel_color(10, 10).to_color).to eq(Magick::Pixel.from_color('red').to_color)
      expect(result.pixel_color(9, 9).to_color).to eq(Magick::Pixel.from_color('white').to_color)
      expect(result.pixel_color(12, 12).to_color).to eq(Magick::Pixel.from_color('white').to_color)
    end
  end

  it "fills a viewport that is smaller than a unit of the viewbox with 'slice'" do
    image = Magick::Image.new(50, 50) { |options| options.background_color = 'red' }

    [[0.3, 0.6], [0.6, 0.3]].product(%w[xMinYMin xMidYMid xMaxYMax]).each do |(width, height), align|
      result = Magick::RVG.new(100, 100) do |canvas|
        canvas.background_fill = 'white'
        canvas.viewbox(0, 0, 1, 1)
        canvas.image(image, width, height).preserve_aspect_ratio(align, 'slice')
      end.draw

      pixels = width < height ? result.export_pixels(0, 30, 100, 1, 'G') : result.export_pixels(30, 0, 1, 100, 'G')
      expect(pixels[0, 29]).to all(eq(0))
      expect(pixels[33, 67]).to all(eq(Magick::QuantumRange))
    end
  end

  # Regression: ImageMagick resized the image to as many pixels as the viewport had units.
  it 'keeps the pixels of the image in a viewbox with large units' do
    image = Magick::Image.new(100, 100, Magick::GradientFill.new(0, 0, 100, 100, 'red', 'blue'))
    pixels = image.export_pixels(0, 0, 100, 100, 'RGB')

    [[1, 1], [50, 50], [50, 7]].each do |width, height|
      result = Magick::RVG.new(100, 100) do |canvas|
        canvas.viewbox(0, 0, width, height).preserve_aspect_ratio('none')
        canvas.g { |group| group.image(image, width, height).preserve_aspect_ratio('none') }.matrix(1, 0, 0, 1, 0, 0)
      end.draw

      differences = result.export_pixels(0, 0, 100, 100, 'RGB').each_with_index.map { |pixel, i| (pixel - pixels[i]).abs }
      expect(differences.max).to be <= Magick::QuantumRange * 0.01
    end
  end

  # Regression: the size of the image was rounded to whole units.
  it 'draws an image in its exact size and position in a viewbox with large units' do
    [
      [1, [100, 40], [1, 0.4], 'xMinYMin', 0..100, 0..40],
      [1, [100, 60], [1, 0.6], 'xMinYMin', 0..100, 0..60],
      [1, [10, 40], [1, 1], 'xMaxYMin', 75..100, 0..100],
      [1, [40, 10], [1, 1], 'xMinYMid', 0..100, 37..63],
      [10, [2, 2], [5.4, 5.4], 'xMinYMin', 0..54, 0..54]
    ].each do |viewbox, image_size, viewport, align, x, y|
      image = Magick::Image.new(*image_size) { |options| options.background_color = 'red' }

      result = Magick::RVG.new(120, 120) do |canvas|
        canvas.background_fill = 'white'
        canvas.viewbox(0, 0, viewbox * 1.2, viewbox * 1.2)
        canvas.image(image, *viewport).preserve_aspect_ratio(align)
      end.draw

      green = result.export_pixels(0, 0, 120, 120, 'G')
      red = green.each_index.select { |i| green[i].zero? }
      expect(red.map { |i| i % 120 }.minmax).to match([be_within(1).of(x.begin), be_within(1).of(x.end)])
      expect(red.map { |i| i / 120 }.minmax).to match([be_within(1).of(y.begin), be_within(1).of(y.end)])
    end
  end

  it 'draws an image in a pattern the same way in every viewbox' do
    image = Magick::Image.new(100, 100, Magick::GradientFill.new(0, 0, 100, 100, 'red', 'blue'))
    pattern = Magick::RVG::Pattern.new(20, 20) { |content| content.image(image, 20, 20) }

    expected, actual = [100, 10].map do |size|
      Magick::RVG.new(100, 100) do |canvas|
        canvas.viewbox(0, 0, size, size)
        canvas.rect(size, size).styles(fill: pattern)
      end.draw
    end

    expect(actual).to eq(expected)
  end

  it 'draws an image the same way in a group that has a pattern with a viewbox' do
    image = Magick::Image.new(100, 100, Magick::GradientFill.new(0, 0, 100, 100, 'red', 'blue'))
    pattern = Magick::RVG::Pattern.new(20, 20) { |content| content.viewbox(0, 0, 1, 1) }

    expected, actual = ['black', pattern].map do |fill|
      Magick::RVG.new(100, 100) { |canvas| canvas.g { |group| group.image(image, 40, 40) }.styles(fill: fill) }.draw
    end

    expect(actual).to eq(expected)
  end

  it 'does not draw stripes when a transformation shrinks the image in a direction between the axes' do
    [
      [8, 0.5, :rotate, ->(x, y) { x + y }],
      [8, 0.5, :skewX, ->(x, _y) { x }],
      [0.5, 8, :skewY, ->(_x, y) { y }]
    ].each do |sx, sy, transform, position|
      image = Magick::Image.new(120, 120)
      stripes = Array.new(120 * 120) { |i| position.call(i % 120, i / 120) % 4 < 2 ? 0 : Magick::QuantumRange }
      image.import_pixels(0, 0, 120, 120, 'I', stripes)

      result = Magick::RVG.new(240, 240) do |canvas|
        canvas.g.translate(120, 120).scale(sx, sy).__send__(transform, 45).image(image, 20, 20, -10, -10)
      end.draw

      expect(result.export_pixels(118, 118, 4, 4, 'R')).to all(be_within(Magick::QuantumRange * 0.05).of(Magick::QuantumRange / 2))
    end
  end

  it 'draws an image at the right position in a viewbox that is far from the origin' do
    image = Magick::Image.new(130, 137) { |options| options.background_color = 'red' }

    result = Magick::RVG.new(900, 90) do |canvas|
      canvas.background_fill = 'white'
      canvas.viewbox(350_000, 0, 100, 10)
      canvas.image(image, 20, 5, 350_050, 0).preserve_aspect_ratio('none')
    end.draw

    row = result.export_pixels(0, 20, 900, 1, 'G')
    expect(row.index(0)).to eq(450)
  end
end
