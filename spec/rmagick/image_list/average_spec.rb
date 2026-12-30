# frozen_string_literal: true

RSpec.describe Magick::ImageList, "#average" do
  it "works" do
    image_list = described_class.new

    image_list.read(IMAGES_DIR + '/Button_0.gif', IMAGES_DIR + '/Button_0.gif')

    image = image_list.average
    expect(image).to be_instance_of(Magick::Image)

    expect { image_list.average(1) }.to raise_error(ArgumentError)
  end

  it "averages CMYK images" do
    images = %w[red black].map do |color|
      image = Magick::Image.new(4, 4) { |options| options.background_color = color }
      image.colorspace = Magick::CMYKColorspace
      image
    end

    average = described_class.new.push(*images).average

    expect(average.colorspace).to eq(Magick::CMYKColorspace)
    cyan, *others = average.export_pixels(0, 0, 1, 1, "CMYK")
    expect(cyan).to eq(0)
    expect(others).to all(be_within(1).of(Magick::QuantumRange / 2))
  end

  # Regression: ImageMagick 6 read the black channel of the sRGB image, which has none, and crashed.
  it "does not average a CMYK image with an sRGB image on ImageMagick 6", if: Magick::IMAGEMAGICK_VERSION.start_with?("6.") do
    srgb = Magick::Image.new(4, 4)
    cmyk = srgb.copy
    cmyk.colorspace = Magick::CMYKColorspace

    expect { described_class.new.push(srgb, cmyk).average }.to raise_error(ArgumentError, /same colorspace/)
    expect { described_class.new.push(cmyk, srgb).average }.to raise_error(ArgumentError, /same colorspace/)
  end

  it "averages a CMYK image with an sRGB image on ImageMagick 6 if no missing black channel is read", if: Magick::IMAGEMAGICK_VERSION.start_with?("6.") do
    cmyk = Magick::Image.new(4, 4)
    cmyk.colorspace = Magick::CMYKColorspace
    alpha = Magick::Image.new(4, 4)
    alpha.alpha(Magick::ActivateAlphaChannel)
    palette = Magick::Image.new(4, 4)
    palette.class_type = Magick::PseudoClass

    expect(described_class.new.push(alpha, cmyk).average.colorspace).to eq(Magick::SRGBColorspace)
    expect(described_class.new.push(palette, cmyk).average.colorspace).to eq(Magick::CMYKColorspace)

    cmyk.alpha(Magick::ActivateAlphaChannel)
    expect { described_class.new.push(alpha, cmyk).average }.to raise_error(ArgumentError, /same colorspace/)
  end

  it "keeps the list of an image that another list links meanwhile" do
    image = Magick::Image.new(2, 2)
    image_list = described_class.new
    image_list << image
    other = described_class.new
    other << Magick::Image.new(2, 2) << image
    finish = nil

    begin
      average = during_call(-> { finish = pause_in_call { other.append(false) } }) { image_list.average }
    ensure
      appended = finish&.call
    end

    expect(average.columns).to eq(2)
    expect(appended.columns).to eq(4)
  end
end
