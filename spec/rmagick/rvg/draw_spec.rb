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

  # Regression: The transparent parts of a tiled background image were black.
  it 'shows background_fill through the transparent parts of a tiled background image' do
    red_and_transparent = Magick::Image.constitute(2, 1, 'RGBA', [1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0])
    [[nil, 'none'], %w[yellow yellow]].each do |fill, expected|
      rvg = described_class.new(40, 20)
      rvg.background_image = red_and_transparent
      rvg.background_position = :tiled
      rvg.background_fill = fill if fill
      canvas = rvg.draw

      expect(canvas.pixel_color(20, 10)).to eq(Magick::Pixel.from_color('red'))
      expect(canvas.pixel_color(21, 10)).to eq(Magick::Pixel.from_color(expected))
    end
  end

  # Regression: The values of the other colorspace were used as red, green and blue.
  it 'keeps the color of a background image in another colorspace with :fit' do
    [Magick::CMYKColorspace, Magick::LabColorspace, Magick::RGBColorspace].each do |colorspace|
      background = Magick::Image.new(10, 10) { |options| options.background_color = 'navy' }
      background.colorspace = colorspace
      rvg = described_class.new(40, 20)
      rvg.background_image = background
      rvg.background_position = :fit

      color = rvg.draw.pixel_color(20, 10).to_color(Magick::AllCompliance, false, 8, true)
      expect([colorspace, color]).to eq([colorspace, '#000080'])
    end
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
