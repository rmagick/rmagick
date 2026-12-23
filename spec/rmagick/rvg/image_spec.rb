# frozen_string_literal: true

RSpec.describe Magick::RVG::Image do
  def draw_slice(image, size, align)
    Magick::RVG.new(size + 20, size + 20) do |canvas|
      canvas.background_fill = 'white'
      canvas.image(image, size, size, 10, 10).preserve_aspect_ratio(align, 'slice')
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

    result = draw_slice(image, 400, 'xMidYMin')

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
        result = draw_slice(image, 100, "x#{x_align}Y#{y_align}")

        differences = result.export_pixels(10, 10, 100, 100, 'I').each_with_index.map { |pixel, i| (pixel - expected[i]).abs }
        expect(differences.max).to be <= Magick::QuantumRange * 0.01
        expect(result.export_pixels(0, 0, 120, 10, 'I')).to all(eq(Magick::QuantumRange))
        expect(result.export_pixels(0, 0, 10, 120, 'I')).to all(eq(Magick::QuantumRange))
      end
    end
  end
end
