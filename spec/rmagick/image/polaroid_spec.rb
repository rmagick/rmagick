# frozen_string_literal: true

require 'tempfile'

RSpec.describe Magick::Image, '#polaroid' do
  it 'works' do
    image = described_class.new(20, 20)

    expect { image.polaroid }.not_to raise_error
    expect { image.polaroid(5) }.not_to raise_error
    expect(image.polaroid).to be_instance_of(described_class)
    expect { image.polaroid('x') }.to raise_error(TypeError)
    expect { image.polaroid(5, 'x') }.to raise_error(ArgumentError)
  end

  def polaroid_pixels(caption)
    image = described_class.new(200, 20)
    image['Caption'] = caption
    image.polaroid(0).export_pixels
  end

  # Regression: PolaroidImage runs the Caption property through
  # InterpretImageProperties. The property comes from the image file itself, so
  # an uploaded PNG could have a file or a path of the server drawn into the
  # returned image, or keep the call busy with a %[fx:...] that never ends.
  it "draws the Caption property as it is" do
    [
      ['%[fx:1+1]', '2'],
      ['%w', '200'],
      ['50%%', '50%'],
      ['R&amp;D', 'R&D'],
      ['a\\b', 'ab'],
      ['a\\nb', "a\nb"]
    ].each do |caption, interpreted|
      expect(polaroid_pixels(caption)).not_to eq(polaroid_pixels(interpreted)), caption
    end
  end

  it "does not read the file that the Caption property names" do
    Tempfile.create('caption') do |file|
      file.write('text')
      file.close

      ["@#{file.path}", "  @#{file.path}"].each do |caption|
        expect(polaroid_pixels(caption)).not_to eq(polaroid_pixels('text')), caption
      end
    end
  end

  it "keeps the Caption property of the image and of the result" do
    image = described_class.new(20, 20)
    image['Caption'] = '100% \\ R&D user@example.com'

    expect(image.polaroid['Caption']).to eq('100% \\ R&D user@example.com')
    expect(image['Caption']).to eq('100% \\ R&D user@example.com')
  end

  it 'raises an error if the Caption property is longer than 1000 bytes' do
    image = described_class.new(200, 20)
    rows_without_caption = image.polaroid(0).rows

    image['Caption'] = 'x' * 1000
    expect(image.polaroid(0).rows).to be > rows_without_caption

    ['x' * 1001, "\u3042" * 334].each do |caption|
      image['Caption'] = caption
      expect { image.polaroid }.to raise_error(ArgumentError, /must not be longer than 1000 bytes/)
    end

    expect(image.polaroid { image['Caption'] = 'x' }).to be_instance_of(described_class)
    expect { image.polaroid { image['Caption'] = 'x' * 1001 } }.to raise_error(ArgumentError)
  end

  it 'draws no caption if the Caption property is empty or has only line breaks' do
    image = described_class.new(200, 20)
    without_caption = image.polaroid(0).export_pixels

    ['', "\n", "\n\n\n"].each do |caption|
      image['Caption'] = caption
      result = image.polaroid(0)

      expect(result.export_pixels).to eq(without_caption), caption.inspect
      expect(result['Caption']).to eq(caption)
    end
  end

  it "draws a Caption property that the options block sets" do
    image = described_class.new(200, 20)
    result = image.polaroid(0) { |_options| image['Caption'] = '%[fx:1+1]' }

    expect(result.export_pixels).to eq(polaroid_pixels('%[fx:1+1]'))
  end

  it 'raises an error when the options block destroys the image' do
    image = described_class.new(20, 20)

    expect { image.polaroid { image.destroy! } }.to raise_error(Magick::DestroyedImageError)
  end

  it 'draws the whole caption on a cropped image' do
    plain = described_class.new(300, 20)
    cropped = described_class.new(1400, 60).crop(1000, 20, 300, 20)

    from_plain, from_cropped = [plain, cropped].map do |image|
      image['Caption'] = 'Hello World'
      image.polaroid(0)
    end

    expect(from_cropped.export_pixels).to eq(from_plain.export_pixels)
  end
end
