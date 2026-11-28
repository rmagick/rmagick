# frozen_string_literal: true

RSpec.describe Magick::Image, "#add_noise" do
  it "works" do
    image = described_class.new(20, 20)

    Magick::NoiseType.values do |noise|
      expect { image.add_noise(noise) }.not_to raise_error
    end
    expect { image.add_noise(0) }.to raise_error(TypeError)
  end

  it 'leaves the alpha channel unchanged' do
    image = described_class.new(20, 20) { |options| options.background_color = 'rgba(128,64,32,0.4)' }
    red, alpha = image.export_pixels(0, 0, 1, 1, 'RA')

    reds, alphas = image.add_noise(Magick::GaussianNoise).export_pixels(0, 0, 20, 20, 'RA').each_slice(2).to_a.transpose

    expect(alphas).to all eq(alpha)
    expect(reds).not_to eq([red] * reds.size)
  end
end
