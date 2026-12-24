# frozen_string_literal: true

require 'tmpdir'

RSpec.describe Magick::Image, '#distortion_channel' do
  it 'works' do
    image1 = described_class.new(20, 20)

    metric = image1.distortion_channel(image1, Magick::MeanAbsoluteErrorMetric)
    expect(metric).to be_instance_of(Float)
    expect(metric).to eq(0.0)

    expect { image1.distortion_channel(image1, Magick::MeanSquaredErrorMetric) }.not_to raise_error
    expect { image1.distortion_channel(image1, Magick::PeakAbsoluteErrorMetric) }.not_to raise_error
    expect { image1.distortion_channel(image1, Magick::PeakSignalToNoiseRatioErrorMetric) }.not_to raise_error
    expect { image1.distortion_channel(image1, Magick::RootMeanSquaredErrorMetric) }.not_to raise_error
    expect { image1.distortion_channel(image1, Magick::MeanSquaredErrorMetric, Magick::RedChannel, Magick::BlueChannel) }.not_to raise_error
    expect { image1.distortion_channel(image1, Magick::NormalizedCrossCorrelationErrorMetric) }.not_to raise_error
    expect { image1.distortion_channel(image1, Magick::FuzzErrorMetric) }.not_to raise_error
    expect { image1.distortion_channel(image1, 2) }.to raise_error(TypeError)
    expect { image1.distortion_channel(image1, Magick::RootMeanSquaredErrorMetric, 2) }.to raise_error(TypeError)
    expect { image1.distortion_channel }.to raise_error(ArgumentError)
    expect { image1.distortion_channel(image1) }.to raise_error(ArgumentError)

    image2 = described_class.new(20, 20)
    image2.destroy!
    expect { image1.distortion_channel(image2, Magick::MeanSquaredErrorMetric) }.to raise_error(Magick::DestroyedImageError)
  end

  it 'does not crash when ImageMagick cannot allocate a pixel cache' do
    image1 = described_class.new(20, 20) { |options| options.background_color = 'red' }
    image2 = described_class.new(20, 20) { |options| options.background_color = 'blue' }
    expected = image1.distortion_channel(image2, Magick::RootMeanSquaredErrorMetric)
    resources = %i[area memory map disk]
    limits = resources.to_h { |resource| [resource, Magick.limit_resource(resource, 0)] }

    expect(image1.distortion_channel(image2, Magick::RootMeanSquaredErrorMetric)).to eq(expected)
  ensure
    limits&.each { |resource, limit| Magick.limit_resource(resource, limit) }
  end

  it 'accepts an ImageList argument' do
    image = described_class.new(20, 20)

    image_list = Magick::ImageList.new
    image_list.new_image(10, 10)
    expect { image.distortion_channel(image_list, Magick::MeanAbsoluteErrorMetric) }.not_to raise_error
    expect { image.distortion_channel(image_list, Magick::MeanSquaredErrorMetric, Magick::RedChannel, Magick::BlueChannel) }.not_to raise_error
  end

  it 'raises an error when the pixels of an image cannot be read' do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'color.png')
      described_class.new(20, 20, Magick::GradientFill.new(0, 0, 20, 20, 'red', 'blue')).write(path)
      pinged = described_class.ping(path).first
      image = described_class.new(20, 20)

      [Magick::MeanAbsoluteErrorMetric, Magick::PerceptualHashErrorMetric].each do |metric|
        expect { image.distortion_channel(pinged, metric) }.to raise_error(RuntimeError, /failed to return a result/)
        expect { pinged.distortion_channel(image, metric) }.to raise_error(RuntimeError, /failed to return a result/)
      end
    end
  end
end
