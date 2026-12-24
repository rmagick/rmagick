# frozen_string_literal: true

RSpec.describe Magick::Image, "#adaptive_threshold" do
  it "works" do
    image = described_class.new(20, 20)

    result = image.adaptive_threshold
    expect(result).to be_instance_of(described_class)

    expect { image.adaptive_threshold(2) }.not_to raise_error
    expect { image.adaptive_threshold(2, 4) }.not_to raise_error
    expect { image.adaptive_threshold(2, 4, 1) }.not_to raise_error
    expect(image.adaptive_threshold(0, 3)).to eq(image)
    expect(image.adaptive_threshold(3, 0)).to eq(image)
    expect { image.adaptive_threshold(2, 4, 1, 2) }.to raise_error(ArgumentError)
  end

  # Regression: ImageMagick read outside of its pixel buffer for a width such as -19.
  it "raises ArgumentError for a negative width or height" do
    image = described_class.new(20, 20)

    expect { image.adaptive_threshold(-19, 3) }.to raise_error(ArgumentError, /-19x3/)
    expect { image.adaptive_threshold(3, -1) }.to raise_error(ArgumentError, /3x-1/)
  end
end
