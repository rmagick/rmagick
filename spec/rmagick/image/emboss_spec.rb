# frozen_string_literal: true

RSpec.describe Magick::Image, '#emboss' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.emboss
    expect(result).to be_instance_of(described_class)
    expect(result).not_to be(image)

    expect { image.emboss(1.0) }.not_to raise_error
    expect { image.emboss(1.0, 0.5) }.not_to raise_error
    expect { image.emboss(1.0, Float::NAN) }.to raise_error(ArgumentError, 'sigma must be finite')
    expect { image.emboss(1.0, Float::INFINITY) }.to raise_error(ArgumentError, 'sigma must be finite')
    expect { image.emboss(1.0, 1e154) }.to raise_error(ArgumentError, 'sigma must be between -1e153 and 1e153')
    expect { image.emboss(1.0, 0.5, 2) }.to raise_error(ArgumentError)
    expect { image.emboss(1.0, 'x') }.to raise_error(TypeError)
    expect { image.emboss('x', 1.0) }.to raise_error(TypeError)
  end
end
