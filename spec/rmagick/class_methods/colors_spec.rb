# frozen_string_literal: true

require "open3"
require "tmpdir"

RSpec.describe Magick, '.colors' do
  it 'works' do
    result = described_class.colors
    expect(result).to be_instance_of(Array)
    result.each do |c|
      expect(c).to be_instance_of(Magick::Color)
      expect(c.name).to be_instance_of(String)
      expect(c.compliance).to be_instance_of(Magick::ComplianceType) unless c.compliance.nil?
      expect(c.color).to be_instance_of(Magick::Pixel)
    end
    described_class.colors { |c| expect(c).to be_instance_of(Magick::Color) }
  end

  def colors_with(color, script)
    Dir.mktmpdir do |dir|
      File.write(File.join(dir, "colors.xml"), <<~XML)
        <?xml version="1.0"?>
        <colormap>
          #{color}
        </colormap>
      XML
      Open3.capture3({ "MAGICK_CONFIGURE_PATH" => dir }, *rmagick_command(script))
    end
  end

  # ImageMagick 6 on Windows crashes when it loads any colors.xml of
  # MAGICK_CONFIGURE_PATH, with or without a name. ImageMagick 7.1.2-37 and
  # later reject a color without a name, and 6.9.13-63 and later skip it.
  imagemagick6 = !imagemagick_version_at_least?("7.0.0")
  nameless_color_rejected = imagemagick_version_at_least?("7.1.2-37")
  nameless_color_skipped = imagemagick6 && imagemagick_version_at_least?("6.9.13-63")

  it "returns nil for the name of a color that has none", unless: (Gem.win_platform? && imagemagick6) || nameless_color_rejected || nameless_color_skipped do
    script = "color = Magick.colors.find { |c| c.name.nil? }; Magick.colors { |_| nil }; print color.color.to_color(Magick::AllCompliance, false, 8, true)"
    output, errors, status = colors_with('<color color="rgb(1,2,3)" compliance="SVG"/>', script)

    expect(status).to be_success, errors
    expect(output).to eq("#010203")
  end

  it "raises MissingColorName for a color that has no name", if: nameless_color_rejected do
    script = "begin; Magick.colors; rescue Magick::ImageMagickError => e; print e.message; end"
    output, errors, status = colors_with('<color color="rgb(1,2,3)" compliance="SVG"/>', script)

    expect(status).to be_success, errors
    expect(output).to include("MissingColorName")
  end

  it "skips a color that has no name", if: nameless_color_skipped && !Gem.win_platform? do
    script = 'names = Magick.colors.map(&:name); print names.include?(nil), ",", names.include?("rmagicknamed")'
    output, errors, status = colors_with(<<~XML, script)
      <color color="rgb(1,2,3)" compliance="SVG"/>
      <color name="rmagicknamed" color="rgb(4,5,6)" compliance="SVG"/>
    XML

    expect(status).to be_success, errors
    expect(output).to eq("false,true")
  end

  it "returns the black of a CMYK color", unless: Gem.win_platform? && !imagemagick_version_at_least?("7.0.0") do
    script = 'print Magick.colors.find { |c| c.name == "rmagickcmyk" }.color.black'
    output, errors, status = colors_with('<color name="rmagickcmyk" color="cmyk(10%,20%,30%,40%)" compliance="SVG"/>', script)

    expect(status).to be_success, errors
    expect(Integer(output)).to eq((Magick::QuantumRange * 0.4).round)
  end

  it "returns the value that the block breaks with" do
    color = described_class.colors { |c| break c }

    expect(color).to be_instance_of(Magick::Color)
  end
end
