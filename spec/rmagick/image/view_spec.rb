# frozen_string_literal: true

RSpec.describe Magick::Image, '#view' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.view(0, 0, 5, 5)
    expect(result).to be_instance_of(Magick::Image::View)

    image.view(0, 0, 5, 5) { |v| expect(v).to be_instance_of(Magick::Image::View) }

    expect { image.view(-1, 0, 5, 5) }.to raise_error(RangeError)
    expect { image.view(0, -1, 5, 5) }.to raise_error(RangeError)
    expect { image.view(1, 0, image.columns, 5) }.to raise_error(RangeError)
    expect { image.view(0, 1, 5, image.rows) }.to raise_error(RangeError)
    expect { image.view(0, 0, 0, 1) }.to raise_error(ArgumentError)
    expect { image.view(0, 0, 1, 0) }.to raise_error(ArgumentError)
  end

  # Regression: The copy shared the observers with the pixel of the view.
  it 'notices a change of its pixel, but not of a copy' do
    view = described_class.new(2, 2).view(0, 0, 2, 2)
    pixel = view[0][0]
    [pixel.dup, pixel.clone].each { |copy| copy.red = 1 }

    expect(view.dirty).to be(false)

    pixel.red = 1

    expect(view.dirty).to be(true)
  end
end
