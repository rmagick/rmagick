# frozen_string_literal: true

RSpec.describe Magick::Image::Info, '#[]' do
  it 'works' do
    info = described_class.new

    # 1-argument form
    expect { info['fill'] }.not_to raise_error
    expect(info['fill']).to be(nil)

    expect { info['fill'] = 'red' }.not_to raise_error
    expect(info['fill']).to eq('red')

    expect { info['fill'] = nil }.not_to raise_error
    expect(info['fill']).to be(nil)

    # 2-argument form
    expect { info['tiff', 'bits-per-sample'] = 2 }.not_to raise_error
    expect(info['tiff', 'bits-per-sample']).to eq('2')

    # define and undefine
    expect { info.define('tiff', 'bits-per-sample', 4) }.not_to raise_error
    expect(info['tiff', 'bits-per-sample']).to eq('4')

    expect { info.undefine('tiff', 'bits-per-sample') }.not_to raise_error
    expect(info['tiff', 'bits-per-sample']).to be(nil)
    expect { info.undefine('tiff', 'a' * 10_000) }.to raise_error(ArgumentError)
  end

  # Regression: rm_str2cstr took its argument by value, so the String that
  # #to_str produced was referenced by nothing once it returned and the GC was
  # free to recycle it. The option was then looked up under a corrupted key.
  it 'accepts arguments that respond to #to_str' do
    info = described_class.new
    info['tiff', 'rows-per-strip'] = '8'

    with_gc_stress do
      10.times do
        expect(info[ToStrDuck.new('tiff'), ToStrDuck.new('rows-per-strip')]).to eq('8')
      end
    end
  end

  it 'reads the option when the GC compacts while the key is converted', :slow, if: GCCompaction.moves_arguments? do
    info = described_class.new
    info['tiff', 'rows-per-strip'] = '8'
    values = []

    with_gc_compaction do
      10.times { values << info[ToStrDuck.new('tiff'), ToStrDuck.new('rows-per-strip')] }
    end

    expect(values).to eq(['8'] * 10)
  end

  it "keeps the format when converting the key replaces the format" do
    info = described_class.new
    info["tiff", "rows-per-strip"] = "8"
    format = +"tiff"
    key = Object.new
    key.define_singleton_method(:to_str) do
      format.replace("z" * 5000)
      "rows-per-strip"
    end

    expect(info[format, key]).to eq("8")
  end

  # Regression: see the matching example in define_spec.rb. A NUL byte in the
  # format or key cut the option name short, so a different option was read.
  it 'rejects a format or key that contains a NUL byte' do
    info = described_class.new

    expect { info["tiff\u0000evil", 'rows-per-strip'] }.to raise_error(ArgumentError)
    expect { info['tiff', "rows\u0000per"] }.to raise_error(ArgumentError)
  end
end
