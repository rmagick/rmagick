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
end
