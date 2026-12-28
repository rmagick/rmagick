# frozen_string_literal: true

RSpec.describe Magick::Draw, '#draw' do
  it 'works' do
    draw1 = described_class.new
    draw2 = draw1.dup

    image = Magick::Image.new(10, 10)
    draw1.path('M110,100 h-75 a75,75 0 1,0 75,-75 z')
    expect { draw1.draw(image) }.not_to raise_error

    expect { draw2.draw(image) }.to raise_error(ArgumentError)
    expect { draw2.draw('x') }.to raise_error(NoMethodError)
  end

  it 'accepts an ImageList argument' do
    draw = described_class.new

    image_list = Magick::ImageList.new
    image_list.new_image(10, 10)
    draw.path('M110,100 h-75 a75,75 0 1,0 75,-75 z')
    expect { draw.draw(image_list) }.not_to raise_error
  end

  it 'draws a frozen Draw that has a pattern when the GC compacts', :slow, if: GCCompaction.moves_arguments? do
    tile = Magick::Image.new(4, 4) { |options| options.background_color = 'blue' }
    images = Array.new(10) { Magick::Image.new(20, 20) }

    images.each do |image|
      draw = described_class.new
      draw.fill_pattern = tile
      # The freed strings leave room that the compaction moves the primitives to.
      holes = Array.new(500) { ' ' * 19 }
      draw.primitive('rectangle 2,2 17,17')
      holes.clear
      draw.freeze

      with_gc_compaction { draw.draw(image) }
    end

    expect(images.map { |image| image.pixel_color(10, 10) }).to all(eq(Magick::Pixel.from_color('blue')))
  end
end
