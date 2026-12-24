# frozen_string_literal: true

require 'tempfile'

RSpec.describe Magick::ImageList::Montage, '#title=' do
  it 'works' do
    montage = described_class.new

    expect { montage.title = 'sample' }.not_to raise_error
  end

  # Regression: ImageMagick replaced the escapes and never returned for '%[fx:while(1,1)]'.
  it 'draws the title as it is' do
    image_list = Magick::ImageList.new
    image_list.new_image(200, 40)
    montage = lambda do |title|
      image_list.montage do |options|
        options.geometry = '200x40+2+2'
        options.title = title
      end.first
    end
    metrics = Magick::Draw.new.tap { |draw| draw.pointsize = 24 }.get_type_metrics(image_list, 'M')

    ['title', '%[fx:1+1]', '%f', 'a\\nb', '&lt;', '%[fx:while(1,1)]'].each do |title|
      expected = montage.call('')
      Magick::Draw.new.annotate(expected, expected.columns, metrics.ascent - metrics.descent, 0, 6, title) do |options|
        options.gravity = Magick::CenterGravity
        options.pointsize = 24
      end

      expect(montage.call(title).signature).to eq(expected.signature)
    end
  end

  it 'does not read the file that the title names' do
    image_list = Magick::ImageList.new(IMAGES_DIR + '/Button_0.gif')
    montage = ->(title) { image_list.montage { |options| options.title = title }.first.signature }

    Tempfile.create('title') do |file|
      file.write('text')
      file.close

      ["@#{file.path}", "  @#{file.path}"].each do |title|
        expect(montage.call(title)).not_to eq(montage.call('text'))
      end
    end
  end
end
