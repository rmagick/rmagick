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

  it "yields the properties of a frozen image" do
    image = described_class.new(20, 20)
    image["comment"] = "str_1"
    image.freeze

    yielded = []
    expect(image.properties { |name, value| yielded << [name, value] }).to be(image)
    expect(yielded).to eq([%w[comment str_1]])
  end
end
