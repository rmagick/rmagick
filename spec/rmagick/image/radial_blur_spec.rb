# frozen_string_literal: true

RSpec.describe Magick::Image, '#radial_blur' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.radial_blur(30)
    expect(result).to be_instance_of(described_class)
  end

  # Regression: ImageMagick before 7.1.2-36 and 6.9.13-61 never returned for an angle such as -1.
  # It raised an error for -2.5, which later versions blur in a slightly different way than 2.5.
  it 'ignores the sign of the angle' do
    image = described_class.read(FLOWER_HAT).first

    expect(image.radial_blur(-2.5).signature).to eq(image.radial_blur(2.5).signature)
  end
end
