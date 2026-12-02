# frozen_string_literal: true

RSpec.describe Magick::ImageList, '#sort' do
  it 'works' do
    image_list = described_class.new(*FILES[0..9])

    expect { image_list.sort }.not_to raise_error
    expect { image_list.sort! }.not_to raise_error
  end

  it 'keeps the current image current after sort!' do
    image_list = described_class.new
    [30, 10, 40, 20].each { |width| image_list << Magick::Image.new(width, 1) }
    image_list.scene = 3
    current = image_list.cur_image

    image_list.sort! { |a, b| b.columns <=> a.columns }

    expect(image_list.cur_image).to be(current)
    expect(image_list.scene).to eq(2)
  end
end
