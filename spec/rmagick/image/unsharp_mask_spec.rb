# frozen_string_literal: true

RSpec.describe Magick::Image, '#unsharp_mask' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.unsharp_mask
    expect(result).to be_instance_of(described_class)

    expect { image.unsharp_mask(2.0) }.not_to raise_error
    expect { image.unsharp_mask(2.0, 1.0) }.not_to raise_error
    expect { image.unsharp_mask(2.0, 1.0, 0.50) }.not_to raise_error
    expect { image.unsharp_mask(2.0, 1.0, 0.50, 0.10) }.not_to raise_error
    expect { image.unsharp_mask(2.0, 1.0, 0.50, 0.10, 2) }.to raise_error(ArgumentError)
    expect { image.unsharp_mask(-2.0, 1.0, 0.50, 0.10) }.to raise_error(ArgumentError)
    expect { image.unsharp_mask(2.0, 0.0, 0.50, 0.10) }.to raise_error(ArgumentError)
    expect { image.unsharp_mask(2.0, Float::NAN, 0.50, 0.10) }.to raise_error(ArgumentError, 'sigma must be finite')
    expect { image.unsharp_mask(2.0, Float::INFINITY, 0.50, 0.10) }.to raise_error(ArgumentError, 'sigma must be finite')
    expect { image.unsharp_mask(2.0, 1e154, 0.50, 0.10) }.to raise_error(ArgumentError, 'sigma must be between -1e153 and 1e153')
    expect { image.unsharp_mask(2.0, 1.0, 0.0, 0.10) }.to raise_error(ArgumentError)
    expect { image.unsharp_mask(2.0, 1.0, 0.01, -0.10) }.to raise_error(ArgumentError)
    expect { image.unsharp_mask('x') }.to raise_error(TypeError)
    expect { image.unsharp_mask(2.0, 'x') }.to raise_error(TypeError)
    expect { image.unsharp_mask(2.0, 1.0, 'x') }.to raise_error(TypeError)
    expect { image.unsharp_mask(2.0, 1.0, 0.50, 'x') }.to raise_error(TypeError)
  end
end
