# frozen_string_literal: true

require 'tmpdir'

RSpec.describe Magick::Image, '#difference' do
  it 'works' do
    image1 = described_class.read(IMAGES_DIR + '/Button_0.gif').first
    image2 = described_class.read(IMAGES_DIR + '/Button_1.gif').first

    result = image1.difference(image2)
    expect(result).to be_instance_of(Array)
    expect(result.length).to eq(3)
    expect(result[0]).to be_instance_of(Float)
    expect(result[0]).not_to eq(0.0)
    expect(result[1]).to be_instance_of(Float)
    expect(result[1]).not_to eq(0.0)
    expect(result[2]).to be_instance_of(Float)
    expect(result[2]).not_to eq(0.0)

    expect { image1.difference(2) }.to raise_error(NoMethodError)
    image2.destroy!
    expect { image1.difference(image2) }.to raise_error(Magick::DestroyedImageError)
  end

  it 'accepts an ImageList argument' do
    image = described_class.new(20, 20)

    image_list = Magick::ImageList.new
    image_list.new_image(20, 20)
    expect { image.difference(image_list) }.not_to raise_error
  end

  it "leaves a frozen image unchanged" do
    image1 = described_class.read(IMAGES_DIR + '/Button_0.gif').first.freeze
    image2 = described_class.read(IMAGES_DIR + '/Button_1.gif').first

    expect(image1.difference(image2)).to eq(image1.dup.difference(image2))
    expect(image1.mean_error_per_pixel).to eq(0.0)
    expect(image1.properties).not_to have_key("distortion")
  end

  it 'raises an error when the pixels of an image cannot be read' do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'color.png')
      described_class.new(20, 20, Magick::GradientFill.new(0, 0, 20, 20, 'red', 'blue')).write(path)
      pinged = described_class.ping(path).first
      image = described_class.new(20, 20)
      image.difference(described_class.new(20, 20, Magick::SolidFill.new('blue')))
      error = image.mean_error_per_pixel

      expect { image.difference(pinged) }.to raise_error(RuntimeError, /failed to return a result/)
      expect(image.mean_error_per_pixel).to eq(error)
      expect { pinged.difference(image) }.to raise_error(RuntimeError, /failed to return a result/)
      expect { pinged.freeze.difference(image) }.to raise_error(RuntimeError, /failed to return a result/)
    end
  end
end
