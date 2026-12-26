# frozen_string_literal: true

RSpec.describe Magick::Image::Info, '#[]=' do
  it 'works' do
    info = described_class.new

    expect { info['tiff'] = 'xxx' }.not_to raise_error
    expect(info['tiff']).to eq('xxx')
    expect { info['tiff', 'bits-per-sample'] = 'abc' }.not_to raise_error
    expect(info['tiff', 'bits-per-sample']).to eq('abc')
    expect { info['tiff', 'a', 'b'] }.to raise_error(ArgumentError)
    expect { info['tiff', 'a' * 10_000] }.to raise_error(ArgumentError)
    expect { info['tiff', 'a' * 10_000] = 'abc' }.to raise_error(ArgumentError)
    expect { info['tiff', 'a', 'b'] = 'abc' }.to raise_error(ArgumentError)
  end

  # Regression: see the matching example in braces_spec.rb. The option used to
  # be stored under a corrupted key.
  it 'accepts arguments that respond to #to_str' do
    with_gc_stress do
      10.times do
        info = described_class.new
        info[ToStrDuck.new('tiff'), ToStrDuck.new('rows-per-strip')] = '8'

        expect(info['tiff', 'rows-per-strip']).to eq('8')
      end
    end
  end

  it 'stores the option when the GC compacts while the key is converted', :slow, if: GCCompaction.moves_arguments? do
    infos = Array.new(10) { described_class.new }

    with_gc_compaction do
      infos.each { |info| info[ToStrDuck.new('tiff'), ToStrDuck.new('rows-per-strip')] = ToStrDuck.new('8') }
    end

    expect(infos.map { |info| info['tiff:rows-per-strip'] }).to eq(['8'] * 10)
  end

  # ImageMagick matches option keys case-insensitively, so these keys reach the same options as
  # Info#caption=, #comment= and #label=.
  it 'gives the image the caption, comment or label as it is' do
    %w[caption Comment LABEL].each do |key|
      text = "%[fx:1+1] %d \\n &lt; @#{__FILE__}"
      image = Magick::Image.read(FILES[0]) do |options|
        options[key] = text
        expect(options[key]).to eq(text)
      end.first

      expect(image[key]).to eq(text)
    end
  end

  it 'gives the artifacts the caption, comment or label as it is' do
    blob = Magick::ImageList.new(FILES[0], FILES[1]).to_blob { |options| options.format = 'MIFF' }

    %w[caption comment label].each do |key|
      images = Magick::Image.from_blob(blob) { |options| options[key] = "100% \\ R&D\n" }

      expect(images.length).to eq(2)
      expect(images.map { |image| image.artifact(key) }).to all(eq("100% \\ R&D\n"))
    end
    expect(Magick::Image.new(1, 1) { |options| options['comment'] = '100% off' }.artifact('comment')).to eq('100% off')
  end

  it 'keeps the backslashes of other keys' do
    info = described_class.new
    info['tiff'] = '@100%\\n'
    blob = Magick::Image.new(1, 1).to_blob do |options|
      options.format = 'INFO'
      options['format'] = '%[option:tiff]'
      options['tiff'] = '@100%\\n'
    end

    expect(info['tiff']).to eq('@100%\\n')
    expect(blob).to eq('@100%\\n')
  end

  it "keeps the format when converting the key replaces the format" do
    info = described_class.new
    format = +"tiff"
    key = Object.new
    key.define_singleton_method(:to_str) do
      format.replace("z" * 5000)
      "rows-per-strip"
    end

    info[format, key] = "8"
    expect(info["tiff", "rows-per-strip"]).to eq("8")
  end

  # Regression: see the matching example in define_spec.rb. A NUL byte in the
  # format or key cut the option name short, so a different option was set.
  it 'rejects a format or key that contains a NUL byte' do
    info = described_class.new

    expect { info["tiff\u0000evil", 'rows-per-strip'] = '8' }.to raise_error(ArgumentError)
    expect { info['tiff', "rows\u0000per"] = '8' }.to raise_error(ArgumentError)
    expect(info['tiff', 'rows-per-strip']).to be(nil)
  end
end
