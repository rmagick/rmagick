# frozen_string_literal: true

RSpec.describe Magick::Image, '#properties' do
  it 'returns a hash of assigned properties' do
    image = described_class.new(20, 20)

    image['comment'] = 'str_1'
    image['label'] = 'str_2'
    image['jpeg:sampling-factor'] = '2x1,1x1,1x1'
    expected_properties = { 'comment' => 'str_1', 'label' => 'str_2', 'jpeg:sampling-factor' => '2x1,1x1,1x1' }

    expect(image.properties).to eq(expected_properties)
  end

  # Regression: ImageMagick 6 evaluates a property that is named "fx:...", even
  # when the image has a value for it. The name can come from an image file.
  context "with a property whose name begins with 'fx:'" do
    let(:properties) { { "comment" => "str_1", "fx:1+1" => "str_2", "label" => "str_3" } }
    let(:image) do
      described_class.new(20, 20).tap do |image|
        properties.each { |name, value| image[name] = value }
      end
    end

    it "returns the stored values" do
      expect(image.properties).to eq(properties)
    end

    it "yields the stored values" do
      yielded = []
      image.properties { |name, value| yielded << [name, value] }

      expect(yielded).to match_array(properties.to_a)
    end
  end

  # Regression: ImageMagick 6 evaluated the name again to write the image as a PNG
  # or MIFF file, which never ended for "fx:while(1,1)".
  context "with a name that begins with 'fx:' in an image file" do
    let(:imagemagick6) { Magick::IMAGEMAGICK_VERSION.start_with?("6.") }

    it "does not return the name on ImageMagick 6" do
      properties = { "fx:1+1" => "str_1", "FX:2+2" => "str_2", "fx" => "str_3", "comment" => "str_4", "label" => "str_5" }
      image = described_class.new(20, 20)
      image.format = "MIFF"
      properties.each { |name, value| image[name] = value }

      blob = Magick::ImageList.new.push(image, image.copy).to_blob
      images = described_class.from_blob(blob) + described_class.read_inline([blob].pack("m0"))
      images << Marshal.load(Marshal.dump(image)) << described_class._load(image._dump(0))
      Dir.mktmpdir do |dir|
        path = File.join(dir, "fx.miff")
        File.binwrite(path, blob)
        images += described_class.read(path) + described_class.ping(path)
      end
      expect(images.size).to eq(10)

      expected = imagemagick6 ? properties.except("fx:1+1", "FX:2+2") : properties
      expect(images.map { |result| result.properties.slice(*properties.keys) }).to all(eq(expected))
    end

    it "does not return the name from an XMP profile on ImageMagick 6" do
      image = described_class.new(20, 20)
      image.profile!("xmp", <<~XMP)
        <x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#">
        <rdf:Description xmlns:xmp="http://ns.adobe.com/xap/1.0/"><fx:1+1>str</fx:1+1><xmp:Rating>5</xmp:Rating></rdf:Description>
        </rdf:RDF></x:xmpmeta>
      XMP

      expected = imagemagick6 ? { "xmp:Rating" => "5" } : { "fx:1+1" => "str", "xmp:Rating" => "5" }
      expect(image["xmp:Rating"]).to eq("5")
      expect(image.properties).to eq(expected)
      expect(image["XMP:Label"]).to be(nil)
      expect(image.properties).to eq(expected)
    end
  end

  it "yields the properties of a frozen image" do
    image = described_class.new(20, 20)
    image["comment"] = "str_1"
    image.freeze

    yielded = []
    expect(image.properties { |name, value| yielded << [name, value] }).to be(image)
    expect(yielded).to eq([%w[comment str_1]])
  end
end
