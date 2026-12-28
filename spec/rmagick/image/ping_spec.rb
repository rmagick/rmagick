# frozen_string_literal: true

RSpec.describe Magick::Image, '#ping' do
  it 'returns an image from the source, omitting pixel data' do
    result = described_class.ping(IMAGES_DIR + '/Button_0.gif')
    expect(result).to be_instance_of(Array)
    image = result.first
    expect(image).to be_instance_of(described_class)
    expect(image.format).to eq 'GIF'
    expect(image.columns).to eq 127
    expect(image.rows).to eq 120
    expect(image.filename).to match(/Button_0.gif/)
  end

  it 'raises an error when the filename contains a null byte' do
    expect { described_class.ping("#{IMAGES_DIR}/Button_0.gif\0.png") }.to raise_error(ArgumentError)
  end

  # Regression: ImageMagick sets the number of colors of a pinged TGA image, but not the colormap. These calls crashed.
  it 'returns a usable image for a TGA file with a colormap' do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'palette.tga')
      header = [0, 1, 1, 0, 4, 24, 0, 0, 4, 1, 8, 0x20].pack('CCCvvCvvvvCC')
      File.binwrite(path, header + [255, 0, 0, 0, 255, 0, 0, 0, 255, 128, 128, 128].pack('C*') + [0, 1, 2, 3].pack('C*'))
      image = described_class.ping(path).first

      expect(image.class_type).to eq(Magick::PseudoClass)
      expect(image.inspect).to include('4x1', 'PseudoClass 4c')
      expect(image.depth).to eq(8)
      expect(image.set_channel_depth(Magick::AllChannels, 8)).to be(image)
      expect(image.to_blob { |options| options.format = 'MIFF' }).to be_instance_of(String)
    end
  end

  # Regression: The pixel cache of a pinged grayscale image had no indexes on ImageMagick 6. These calls crashed.
  it 'returns a usable image for a grayscale JPEG file' do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'gray.jpg')
      source = described_class.new(16, 12, Magick::GradientFill.new(0, 0, 16, 0, 'black', 'white'))
      source.colorspace = Magick::GRAYColorspace
      source.write(path)
      image = described_class.ping(path).first

      expect(image.class_type).to eq(Magick::PseudoClass)
      expect(image.number_colors).to be_kind_of(Integer)
      expect(image.total_colors).to be_kind_of(Integer)
      expect(image.unique_colors).to be_instance_of(described_class)
      expect(image.sample(8, 6).columns).to eq(8)
    end
  end

  # Regression: A pinged CMYK TIFF image has no black channel on ImageMagick 6. These calls crashed.
  it 'returns an image of a CMYK TIFF file that cannot be blurred on ImageMagick 6', if: Magick::IMAGEMAGICK_VERSION.start_with?('6.') do
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'cmyk.tiff')
      source = described_class.new(16, 12)
      source.colorspace = Magick::CMYKColorspace
      source.write(path)
      image = described_class.ping(path).first

      expect(image.colorspace).to eq(Magick::CMYKColorspace)
      expect { image.motion_blur }.to raise_error(RuntimeError, /failed to return a result/)
      expect { image.radial_blur(10) }.to raise_error(RuntimeError, /failed to return a result/)
      expect { image.radial_blur_channel(10) }.to raise_error(RuntimeError, /failed to return a result/)

      expect(source.motion_blur).to be_instance_of(described_class)
      expect(source.radial_blur(10)).to be_instance_of(described_class)
      expect(source.radial_blur_channel(10)).to be_instance_of(described_class)
    end
  end

  it "frees the images it read when one of its calls is interrupted" do
    Dir.mktmpdir do |dir|
      path = File.join(dir, "image.miff")
      source = described_class.new(64, 64)
      source.write(path)
      source.destroy!
      GC.start
      baseline = Magick.resource_usage(:memory)
      calls = interrupt_each_call(Class.new(StandardError)) do
        described_class.ping(path) { |options| options.colorspace = Magick::GRAYColorspace }
      end
      3.times { GC.start }

      expect(calls).to be_positive
      expect(Magick.resource_usage(:memory)).to be <= baseline
    end
  end
end
