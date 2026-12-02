# frozen_string_literal: true

describe Magick::RVG::PolyShape do
  %i[polygon polyline].each do |method|
    it "leaves the coordinate arrays given to RVG##{method} unchanged" do
      x_coords = [1, 3, 5, 7, 9]
      y_coords = [2, 4]
      Magick::RVG.new(10, 10).public_send(method, x_coords, y_coords)
      expect(x_coords).to eq([1, 3, 5, 7, 9])
      expect(y_coords).to eq([2, 4])
      expect { Magick::RVG.new(10, 10).public_send(method, x_coords, y_coords.freeze) }.not_to raise_error
      expect { Magick::RVG.new(10, 10).public_send(method, [1, 3].freeze, [2, 4, 6, 8]) }.not_to raise_error
    end

    it "repeats the shorter coordinate array given to RVG##{method}" do
      draw = lambda do |*points|
        Magick::RVG.new(10, 10) do |canvas|
          canvas.background_fill = 'white'
          canvas.public_send(method, *points).styles(fill: 'black', stroke: 'black')
        end.draw.export_pixels
      end

      expect(draw.call([1, 3, 5, 7, 9], [2, 4])).to eq(draw.call(1, 2, 3, 4, 5, 2, 7, 4, 9, 2))
      expect(draw.call([1, 3], [2, 4, 6, 8])).to eq(draw.call(1, 2, 3, 4, 1, 6, 3, 8))
    end
  end
end
