# frozen_string_literal: true

RSpec.describe Magick::Image, '#deskew' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.deskew
    expect(result).to be_instance_of(described_class)
    expect(result).not_to be(image)

    expect { image.deskew(0.10) }.not_to raise_error
    expect { image.deskew('95%') }.not_to raise_error
    expect { image.deskew('x') }.to raise_error(ArgumentError)
    expect { image.deskew(0.40, 'x') }.to raise_error(TypeError)
    expect { image.deskew(0.40, 20, [1]) }.to raise_error(ArgumentError)
  end

  def skewed_image(background, foreground)
    image = described_class.new(200, 200) { |options| options.background_color = background }
    draw = Magick::Draw.new
    draw.fill(foreground)
    draw.polygon(40, 60, 160, 45, 165, 140, 45, 155)
    draw.draw(image)
    image.background_color = 'white'
    image
  end

  it 'auto-crops with the average color of a border of auto_crop_width pixels as the background' do
    image = skewed_image('black', 'white')

    plain = image.deskew(0.40)
    cropped = image.deskew(0.40, 20)

    expect(cropped.columns).to be < plain.columns * 0.7
    expect(cropped.rows).to be < plain.rows * 0.7
  end

  it 'takes the border as opaque when it auto-crops an image without an alpha channel' do
    image = skewed_image('white', 'black')
    image.alpha(Magick::DeactivateAlphaChannel)
    cropped = image.deskew(0.40, 10)

    image.background_color = 'none'
    result = image.deskew(0.40, 10)
    expect([result.columns, result.rows]).to eq([cropped.columns, cropped.rows])
  end

  it 'auto-crops with the background color of the image when auto_crop_width is true' do
    image = skewed_image('white', 'black')

    plain = image.deskew(0.40)
    cropped = image.deskew(0.40, true)

    expect(cropped.columns).to be < plain.columns * 0.7
    expect(cropped.rows).to be < plain.rows * 0.7
  end

  def dark_pixels(image)
    image.export_pixels(0, 0, image.columns, image.rows, 'I').count { |value| value < Magick::QuantumRange / 2 }
  end

  it 'keeps the whole content when it auto-crops' do
    image = skewed_image('white', 'black')
    [image.page, Magick::Rectangle.new(300, 300, 40, 50)].each do |page|
      image.page = page
      plain = image.deskew(0.40)
      cropped = image.deskew(0.40, true)
      expect(dark_pixels(cropped)).to eq(dark_pixels(plain))
      expect(cropped).to eq(plain.crop(cropped.page.x, cropped.page.y, cropped.columns, cropped.rows))
    end
  end

  it 'keeps the deskew:auto-crop artifact as it was in the image' do
    image = skewed_image('white', 'black')
    cropped = image.deskew(0.40, true)
    expect(cropped.artifact('deskew:auto-crop')).to be(nil)

    image.define('deskew:auto-crop', 'yes')
    result = image.deskew(0.40)
    expect(result.artifact('deskew:auto-crop')).to eq('yes')
    expect(result).to eq(cropped)
  end

  it 'takes the deskew:auto-crop artifact "1" as an auto_crop_width of 1' do
    image = skewed_image('black', 'white')
    cropped = image.deskew(0.40, 1)
    expect(cropped).not_to eq(image.deskew(0.40, true))

    image.define('deskew:auto-crop', 1)
    expect(image.deskew(0.40)).to eq(cropped)
  end

  it 'uses the deskew:auto-crop option that the image was created with' do
    options = proc { |info| info.define('deskew', 'auto-crop', 'true') }
    image = described_class.new(200, 200, &options).composite(skewed_image('white', 'black'), 0, 0, Magick::CopyCompositeOp)
    result = image.deskew(0.40)
    expect(result.columns).to be < image.columns
    expect(dark_pixels(result)).to eq(dark_pixels(skewed_image('white', 'black').deskew(0.40)))

    image.define('deskew:auto-crop', 'false')
    expect(image.deskew(0.40).columns).to be > image.columns
  end

  it 'returns a transparent pixel when it auto-crops an image without content' do
    image = described_class.new(50, 50)
    image.page = Magick::Rectangle.new(100, 100, 25, 25)
    [nil, 'north', 'west'].each do |edges|
      image.define('trim:edges', edges)
      result = image.deskew(0.40, true)
      expect([result.columns, result.rows]).to eq([1, 1])
      expect(result.pixel_color(0, 0).alpha).to eq(0)
    end
  end

  it 'does not auto-crop when auto_crop_width is false or nil' do
    image = skewed_image('white', 'black')
    plain = image.deskew(0.40)
    image.define('deskew:auto-crop', 'true')

    [false, nil].each do |auto_crop_width|
      result = image.deskew(0.40, auto_crop_width)

      expect([result.columns, result.rows]).to eq([plain.columns, plain.rows])
    end
  end
end
