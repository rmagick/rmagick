# frozen_string_literal: true

RSpec.describe Magick::Image, '#excerpt' do
  it 'works' do
    image1 = described_class.new(20, 20)
    image2 = described_class.new(200, 200)

    result = image1.excerpt(20, 20, 50, 100)
    expect(result).not_to be(image2)
    expect(result.columns).to eq(50)
    expect(result.rows).to eq(100)

    image2.excerpt!(20, 20, 50, 100)
    expect(image2.columns).to eq(50)
    expect(image2.rows).to eq(100)
  end

  # Regression: ImageMagick read outside of the pixels of the image for a height of 0.
  it 'raises ArgumentError unless the width and height are positive' do
    image = described_class.new(20, 20)

    [[5, 0], [0, 5], [5, -1], [-1, 5]].each do |width, height|
      expect { image.excerpt(15, 0, width, height) }.to raise_error(ArgumentError, /#{width}x#{height}\+15\+0/)
      expect { image.excerpt!(15, 0, width, height) }.to raise_error(ArgumentError, /#{width}x#{height}\+15\+0/)
    end
    expect([image.columns, image.rows]).to eq([20, 20])
  end
end
