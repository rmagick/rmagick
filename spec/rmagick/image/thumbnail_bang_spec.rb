# frozen_string_literal: true

RSpec.describe Magick::Image, '#thumbnail!' do
  it 'works' do
    image = described_class.new(20, 20)

    result = image.thumbnail!(2)
    expect(result).to be(image)

    image.freeze
    expect { image.thumbnail!(0.50) }.to raise_error(FrozenError)
  end

  it 'does not keep the path of the source file' do
    image = described_class.read(IMAGES_DIR + '/Flower_Hat.jpg').first
    image.thumbnail!(20, 25)

    expect(image['Thumb::URI']).to be(nil)
    expect(image['Thumb::Image::Width']).to eq('200')
  end
end
