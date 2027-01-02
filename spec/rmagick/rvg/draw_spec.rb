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

  # Regression: The opacity replaced the alpha, so 'none' gave a black background.
  it 'multiplies the alpha of the background_fill by the background_fill_opacity' do
    {
      ['none', 1.0] => 0.0,
      ['#ff000080', 1.0] => 0.5,
      ['#ff000080', 0.5] => 0.25,
      ['rgba(255,0,0,100%)', 0.5] => 0.5
    }.each do |(color, opacity), alpha|
      rvg = described_class.new(4, 4)
      rvg.background_fill = color
      rvg.background_fill_opacity = opacity

      expect(rvg.draw.pixel_color(0, 0).alpha).to be_within(Magick::QuantumRange / 100).of(alpha * Magick::QuantumRange)
    end
  end

  # Regression: #draw set the alpha of this Pixel.
  it 'does not change the Pixel given to background_fill=' do
    pixel = Magick::Pixel.from_color('red')
    rvg = described_class.new(4, 4)
    rvg.background_fill = pixel
    rvg.background_fill_opacity = 0.5

    expect { rvg.draw }.not_to change(pixel, :alpha)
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

  # Regression: Drawing an RVG without a viewbox set the viewbox to the size of the RVG.
  it 'does not change how the RVG is drawn by #use with another size' do
    sizes = [[20, 10], [80, 90]]
    [nil, 'none'].each do |align|
      inner = described_class.new(40, 30) { |canvas| canvas.rect(20, 10).styles(fill: 'red') }
      inner.preserve_aspect_ratio(align) if align
      draw_in_sizes = lambda do
        sizes.map do |width, height|
          described_class.new(80, 90) { |canvas| canvas.use(inner, 0, 0, width, height) }.draw.export_pixels
        end
      end

      expected = draw_in_sizes.call
      inner.draw

      expect(draw_in_sizes.call).to eq(expected)
    end
  end

  it 'scales and aligns the viewbox as #preserve_aspect_ratio says' do
    {
      %w[none] => ['scale 6,3'],
      %w[xMinYMin meet] => ['scale 3,3'],
      %w[xMidYMid meet] => ['translate 15,0', 'scale 3,3'],
      %w[xMaxYMax meet] => ['translate 30,0', 'scale 3,3'],
      %w[xMinYMin slice] => ['scale 6,6'],
      %w[xMidYMid slice] => ['translate 0,-15', 'scale 6,6'],
      %w[xMaxYMax slice] => ['translate 0,-30', 'scale 6,6']
    }.each do |arguments, transforms|
      rvg = described_class.new(60, 30).viewbox(0, 0, 10, 10).preserve_aspect_ratio(*arguments)
      gc = Magick::RVG::Utility::GraphicContext.new
      rvg.add_outermost_primitives(gc)

      expect(gc.inspect.lines(chomp: true).grep(/\A(translate|scale) /)).to eq(transforms)
    end
  end
end
