# frozen_string_literal: true

RSpec.describe Magick::Image::Info, '#caption' do
  it 'works' do
    info = described_class.new

    expect { info.caption = 'string' }.not_to raise_error
    expect(info.caption).to eq('string')
    expect { info.caption = nil }.not_to raise_error
    expect(info.caption).to be(nil)
    expect { Magick::Image.new(20, 20) { |options| options.caption = 'string' } }.not_to raise_error
  end

  # Regression: ImageMagick replaced the escapes and never returned for '%[fx:while(1,1)]'. It also
  # read the file that a caption with '@' names.
  it 'gives the image the caption as it is' do
    [
      '%[fx:1+1]',
      '%[fx:while(1,1)]',
      '%d/%f %wx%h 100%',
      'a\\nb \\ &lt; &amp;',
      "  two\r\nlines\n",
      "@#{__FILE__}",
      " @#{__FILE__}",
      "%[fx:@#{__FILE__}]",
      'user@example.com'
    ].each do |caption|
      image = Magick::Image.read(FILES[0]) do |options|
        options.caption = caption
        expect(options.caption).to eq(caption)
      end.first

      expect(image['caption']).to eq(caption)
    end
  end
end
