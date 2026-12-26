# frozen_string_literal: true

RSpec.describe Magick::ImageList, "#write" do
  around { |example| Dir.mktmpdir { |dir| Dir.chdir(dir) { example.run } } }

  it "works" do
    image_list = described_class.new

    image_list.read(IMAGES_DIR + '/Button_0.gif')

    image_list.write('temp.gif')

    image_list = described_class.new('temp.gif')
    expect(image_list.format).to eq('GIF')
    FileUtils.rm('temp.gif')

    image_list.write('jpg:temp.foo')
    image_list = described_class.new('temp.foo')
    expect(image_list.format).to eq('JPEG')
    FileUtils.rm('temp.foo')

    image_list.write('temp.0') { |options| options.format = 'JPEG' }
    image_list = described_class.new('temp.0')
    expect(image_list.format).to eq('JPEG')
    FileUtils.rm('temp.0')

    f = File.new('test.0', 'wb')
    image_list.write(f) { |options| options.format = 'JPEG' }
    f.close
    image_list = described_class.new('test.0')
    expect(image_list.format).to eq('JPEG')
    FileUtils.rm('test.0')
  end

  it "raises an error when images is not set" do
    image_list = described_class.new

    image_list.instance_variable_set(:@images, nil)
    Dir.mktmpdir do |dir|
      expect { image_list.write(File.join(dir, 'temp.gif')) }.to raise_error(TypeError, /@images/)
    end
  end

  it "raises an error when the filename contains a null byte" do
    image_list = described_class.new
    image_list.read(IMAGES_DIR + '/Button_0.gif')

    Dir.mktmpdir do |dir|
      truncated = File.join(dir, 'temp.php')

      expect { image_list.write("#{truncated}\0.gif") }.to raise_error(ArgumentError)
      expect(File.exist?(truncated)).to be(false)
    end
  end

  it "issue #1375" do
    # https://commons.wikimedia.org/wiki/File:Animhorse.gif
    image_list = described_class.new(File.join(FIXTURE_PATH, 'animhorse.gif'))

    File.open(File.join(Dir.tmpdir, 'out.gif'), 'wb') do |f|
      image_list.write(f)
    end

    Tempfile.create('out.gif', mode: File::BINARY) do |f|
      image_list.write(f)
    end
  end

  it 'splits the images when the thread is interrupted' do
    cancelled = Class.new(StandardError)
    image_list = described_class.new
    2.times { image_list.new_image(1000, 1000) }

    Dir.mktmpdir do |dir|
      interrupt(cancelled) { image_list.write(File.join(dir, 'list.png')) { |info| info.colorspace = Magick::GRAYColorspace } }
      image_list[0].write(File.join(dir, 'first.miff'))

      expect(File.exist?(File.join(dir, 'first.miff'))).to be(true)
    end
  end

  it 'does not let an image be frozen while it copies a later frozen image' do
    image = Magick::Image.new(2, 2)
    image_list = described_class.new
    image_list << image << Magick::Image.new(2, 2).freeze
    error = nil
    freeze = lambda do
      image.freeze
    rescue RuntimeError => e
      error = e.message
    end

    Dir.mktmpdir do |dir|
      during_call(freeze) { image_list.write(File.join(dir, 'temp.miff')) }
    end

    expect(error).to eq('object is in use by another fiber')
    expect(image).not_to be_frozen
  end
end
