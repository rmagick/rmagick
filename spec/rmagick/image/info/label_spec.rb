# frozen_string_literal: true

RSpec.describe Magick::Image::Info, '#label' do
  it 'works' do
    info = described_class.new

    expect { info.label = 'string' }.not_to raise_error
    expect(info.label).to eq('string')
    expect { info.label = nil }.not_to raise_error
    expect(info.label).to be(nil)
  end

  # Regression: ImageMagick replaced the escapes and never returned for '%[fx:while(1,1)]'. It also
  # read the file that a label with '@' names.
  it 'gives the image the label as it is' do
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
    ].each do |label|
      image = Magick::Image.ping(FILES[0]) do |options|
        options.label = label
        expect(options.label).to eq(label)
      end.first

      expect(image['label']).to eq(label)
    end
  end
end
