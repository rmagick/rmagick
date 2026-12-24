# frozen_string_literal: true

describe Magick::RVG, '#draw' do
  it 'draws a transparent background by default' do
    image = described_class.new(4, 4).draw

    expect(image.pixel_color(0, 0).alpha).to eq(Magick::TransparentAlpha)
  end

  it 'draws the background_fill with the background_fill_opacity' do
    rvg = described_class.new(4, 4)
    rvg.background_fill = 'red'
    rvg.background_fill_opacity = 0.5

    pixel = rvg.draw.pixel_color(0, 0)
    expect(pixel.red).to eq(Magick::QuantumRange)
    expect(pixel.alpha).to be_within(1).of(Magick::QuantumRange / 2)
  end

  it 'draws text relative to a background image that has a page offset' do
    plain = Magick::Image.new(60, 40)
    cropped = Magick::Image.new(200, 200).crop(20, 10, 60, 40)

    from_plain, from_cropped = [plain, cropped].map do |background|
      rvg = described_class.new(60, 40) do |canvas|
        canvas.background_image = background
        canvas.text(5, 25, 'Ab')
      end
      rvg.draw
    end

    expect(from_plain.export_pixels).not_to eq(plain.export_pixels)
    expect(from_cropped.export_pixels).to eq(from_plain.export_pixels)
    expect([from_cropped.page, cropped.page]).to all(eq(Magick::Rectangle.new(200, 200, 20, 10)))
  end
end
