# frozen_string_literal: true

RSpec.describe Magick::ImageList::Montage, '#title=' do
  it 'works' do
    montage = described_class.new

    expect { montage.title = 'sample' }.not_to raise_error
  end

  # Regression: ImageMagick replaced the escapes and never returned for '%[fx:while(1,1)]'. It also
  # drew the file that a title with '@' names.
  it 'draws the title as it is' do
    image_list = Magick::ImageList.new(FILES[0])
    draw = lambda do |title|
      image_list.montage { |options| options.title = title }.first.export_pixels
    end

    expect(draw.call('%[fx:1+1]')).not_to eq(draw.call('2'))
    expect(draw.call('%f')).not_to eq(draw.call(File.basename(FILES[0])))
    expect(draw.call('&lt;')).not_to eq(draw.call('<'))
    expect { draw.call('%[fx:while(1,1)]') }.not_to raise_error
    expect { draw.call("@#{__FILE__}") }.not_to raise_error
  end
end
