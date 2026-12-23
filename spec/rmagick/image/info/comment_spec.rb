# frozen_string_literal: true

RSpec.describe Magick::Image::Info, '#comment' do
  it 'works' do
    info = described_class.new

    expect { info.comment = 'comment' }.not_to raise_error
    expect(info.comment).to eq('comment')
  end

  # Regression: ImageMagick replaced the escapes and never returned for '%[fx:while(1,1)]'. It also
  # read the file that a comment with '@' names.
  it 'gives the image the comment as it is' do
    blob = Magick::Image.new(20, 20).to_blob { |options| options.format = 'PNG' }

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
    ].each do |comment|
      image = Magick::Image.from_blob(blob) do |options|
        options.comment = comment
        expect(options.comment).to eq(comment)
      end.first

      expect(image['comment']).to eq(comment)
    end
  end
end
