# frozen_string_literal: true

RSpec.describe Magick::Image, '#write' do
  around { |example| Dir.mktmpdir { |dir| Dir.chdir(dir) { example.run } } }

  it 'works' do
    image1 = described_class.new(20, 20)

    image1.write('temp.gif')
    image2 = described_class.read('temp.gif')
    expect(image2.first.format).to eq('GIF')
    FileUtils.rm('temp.gif')

    image1.write('jpg:temp.foo')
    image2 = described_class.read('temp.foo')
    expect(image2.first.format).to eq('JPEG')
    FileUtils.rm('temp.foo')

    image1.write('temp.0') { |options| options.format = 'JPEG' }
    image2 = described_class.read('temp.0')
    expect(image2.first.format).to eq('JPEG')

    # JPEG has two names.
    image1.write('jpeg:temp.0') { |options| options.format = 'JPEG' }
    image2 = described_class.read('temp.0')
    expect(image2.first.format).to eq('JPEG')

    image1.write('jpg:temp.0') { |options| options.format = 'JPG' }
    image2 = described_class.read('temp.0')
    expect(image2.first.format).to eq('JPEG')

    image1.write('jpg:temp.0') { |options| options.format = 'JPEG' }
    image2 = described_class.read('temp.0')
    expect(image2.first.format).to eq('JPEG')

    image1.write('jpeg:temp.0') { |options| options.format = 'JPG' }
    image2 = described_class.read('temp.0')
    expect(image2.first.format).to eq('JPEG')

    expect do
      image1.write('gif:temp.0') { |options| options.format = 'JPEG' }
    end.to raise_error(RuntimeError)

    f = File.new('test.0', 'wb')
    image1.write(f) { |options| options.format = 'JPEG' }
    f.close
    image2 = described_class.read('test.0')
    expect(image2.first.format).to eq('JPEG')
    FileUtils.rm('test.0')

    image1.write('test.webp')
    image2 = described_class.read('test.webp')
    expect(image2.first.format).to eq('WEBP')
    begin
      FileUtils.rm('test.webp')
    rescue StandardError
      nil
    end # Avoid failure on AppVeyor

    f = File.new('test.0', 'wb')
    described_class.new(100, 100).write(f) do |options|
      options.format = 'JPEG'
      options.colorspace = Magick::CMYKColorspace
    end
    f.close
    image2 = described_class.read('test.0')
    expect(image2.first.format).to eq('JPEG')
    FileUtils.rm('test.0')
  end

  it 'raises an error when the filename contains a null byte' do
    image = described_class.new(20, 20)
    image.format = 'PNG'

    Dir.mktmpdir do |dir|
      truncated = File.join(dir, 'temp.php')

      expect { image.write("#{truncated}\0.png") }.to raise_error(ArgumentError)
      expect(File.exist?(truncated)).to be(false)
    end
  end

  it "leaves a frozen image unchanged" do
    image = described_class.new(4, 4) { |options| options.background_color = "red" }.freeze

    Dir.mktmpdir do |dir|
      image.write(File.join(dir, "temp.gif"))
      written = described_class.read(File.join(dir, "temp.gif")).first
      expect(written.pixel_color(0, 0)).to eq(image.pixel_color(0, 0))
    end
    expect(image.filename).to eq("")
    expect(image.class_type).to eq(Magick::DirectClass)
  end

  it "raises FrozenError when the block freezes the image" do
    image = described_class.new(2, 2)

    Dir.mktmpdir do |dir|
      expect { image.write(File.join(dir, "temp.png")) { image.freeze } }.to raise_error(FrozenError)
    end
    expect(image.filename).to eq("")
  end
end
