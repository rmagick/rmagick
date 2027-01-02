# frozen_string_literal: true

require 'rvg/rvg'

RSpec.describe Magick::RVG::ClipPath do
  def draw
    Magick::RVG.new(100, 100) do |canvas|
      canvas.background_fill = 'white'
      yield canvas
    end.draw
  end

  def clip_path(*args)
    described_class.new { |path| path.rect(*args) }
  end

  # The columns and rows that have a blue pixel
  def blue_area(image)
    blue = image.columns.times.to_a.product(image.rows.times.to_a).select { |x, y| image.pixel_color(x, y).red.zero? }
    [blue.map(&:first).minmax, blue.map(&:last).minmax]
  end

  {
    "an image with slice": lambda { |rvg, _clip_path|
      rvg.image(Magick::Image.new(20, 10), 10, 10).preserve_aspect_ratio('xMidYMid', 'slice')
    },
    "a nested RVG": ->(rvg, _clip_path) { rvg.rvg(10, 10) { |inner| inner.rect(5, 5).styles(fill: 'none') } },
    "a shape with a clipping path": ->(rvg, clip_path) { rvg.rect(10, 10).styles(fill: 'none', clip_path: clip_path) },
    "a group with a clipping path": lambda { |rvg, clip_path|
      rvg.g.styles(clip_path: clip_path) { |group| group.rect(10, 10).styles(fill: 'none') }
    }
  }.each do |name, element|
    it "keeps the clipping path of the RVG around it after #{name}" do
      image = draw do |canvas|
        canvas.rvg(50, 40) do |rvg|
          rvg.viewbox(5, 5, 100, 80)
          element.call(rvg, clip_path(5, 5))
          rvg.rect(200, 200).styles(fill: 'blue')
        end
      end

      expect(blue_area(image)).to eq([[0, 50], [0, 40]])
    end
  end

  it 'keeps the viewport of a scaled canvas after a nested RVG' do
    image = draw do |canvas|
      canvas.scale(0.5)
      canvas.rvg(10, 10) { |inner| inner.rect(5, 5).styles(fill: 'none') }
      canvas.rect(200, 200).styles(fill: 'blue')
    end

    expect(blue_area(image)).to eq([[0, 50], [0, 50]])
  end

  it 'draws the same image with and without clipped elements between transformed elements' do
    images = [false, true].map do |clipped|
      draw do |canvas|
        canvas.g.translate(50, 10).rotate(20).styles(clip_path: clip_path(30, 60)) do |group|
          inner = group.g.scale(2, 0.5).skewX(10)
          clip = -> { inner.rect(5, 5).styles(fill: 'none', clip_path: clip_path(1, 1)) if clipped }
          clip.call
          inner.rect(20, 90).styles(fill: 'blue')
          clip.call
          inner.text(0, 80, 'RVG').styles(font_size: 60, fill: 'green')
          clip.call
          inner.image(Magick::Image.new(20, 20) { |options| options.background_color = 'red' }, 10, 40, 2, 20)
        end
      end
    end

    expect(images[1].difference(images[0])[1]).to be < 0.001
  end

  it 'keeps the clipping path in a viewbox far from the origin' do
    image = draw do |canvas|
      canvas.rvg(50, 50) do |rvg|
        rvg.viewbox(1_000_000, 0, 9, 20)
        rvg.rect(5, 5).styles(fill: 'none', clip_path: clip_path(1, 1))
        rvg.rect(200, 200, 999_900, -100).styles(fill: 'blue')
      end
    end

    expect(blue_area(image)).to eq([[0, 50], [0, 50]])
  end

  it 'keeps the clipping path for a shape that is flattened to a line' do
    image = draw do |canvas|
      canvas.rvg(50, 40) do |rvg|
        rvg.rect(5, 5).styles(fill: 'none', clip_path: clip_path(1, 1))
        rvg.g.scale(1, 0).translate(0, 20).rect(95, 95).styles(stroke: 'blue', stroke_width: 3)
      end
    end

    expect(blue_area(image)[0]).to eq([0, 50])
  end

  {
    "a pattern with gaps": { fill: Magick::RVG::Pattern.new(10, 10) { |pattern| pattern.rect(4, 4) } },
    "another fill rule": { fill_rule: 'evenodd' },
    "another clipping rule": { clip_rule: 'evenodd' }
  }.each do |name, styles|
    it "keeps the shape of the clipping path in a group that has #{name}" do
      path = described_class.new { |clip| clip.path('M10,10 h60 v60 h-60 z M30,30 h20 v20 h-20 z') }
      picture = Magick::Image.new(9, 9) { |options| options.background_color = 'blue' }
      images = Array.new(2) do |index|
        draw do |canvas|
          canvas.g.styles(fill_rule: 'nonzero').g.styles(clip_path: path).g.styles(**styles) do |group|
            group.rect(5, 5, 90, 90).styles(clip_path: clip_path(1, 1)) if index == 1
            group.image(picture, 90, 90)
          end
        end
      end

      expect(blue_area(images[0])).to eq([[10, 70], [10, 70]])
      expect(images[1]).to eq(images[0])
    end
  end

  it 'keeps the clipping path of a text after a Tspan that has its own one' do
    path = described_class.new { |clip| clip.path('M0,0 h100 v100 h-100 z M20,20 h60 v60 h-60 z') }
    images = Array.new(2) do |index|
      draw do |canvas|
        canvas.text(95, 95, '.').styles(clip_path: path, fill_rule: 'nonzero') do |text|
          text.tspan('x', 0, 5).styles(clip_path: clip_path(1, 1, 90, 90)) if index == 1
          text.tspan('RVG', 0, 70).styles(font_size: 50, fill: 'blue')
        end
      end
    end

    expect(images[1]).to eq(images[0])
  end

  # ImageMagick knows the bounding box only while it draws a shape that has the path.
  {
    "a text": ->(canvas, path) { canvas.text(95, 95, '.').styles(clip_path: path) },
    "a group": ->(canvas, path) { canvas.g.styles(clip_path: path) }
  }.each do |name, parent|
    it "does not hide the elements in #{name} that is clipped to its bounding box" do
      image = draw do |canvas|
        container = parent.call(canvas, described_class.new('objectBoundingBox') { |clip| clip.rect(1, 1) })
        text = container.is_a?(Magick::RVG::Text) ? container : container.text(0, 0)
        text.tspan('x', 0, 5).styles(clip_path: clip_path(1, 1, 90, 90))
        text.tspan('RVG', 0, 70).styles(font_size: 50, fill: 'blue')
      end

      expect(blue_area(image)).not_to eq([[nil, nil], [nil, nil]])
    end
  end

  it 'draws a shape in a group when both use the same clipping path of a bounding box' do
    path = described_class.new('objectBoundingBox') { |clip| clip.rect(0.5, 0.5) }

    image = draw do |canvas|
      canvas.g.styles(clip_path: path) { |group| group.rect(40, 40).styles(fill: 'blue', clip_path: path) }
    end

    expect(blue_area(image)).to eq([[0, 20], [0, 20]])
  end

  it 'draws the same image with one clipping path and with two equal ones in groups that have other font sizes' do
    paths = Array.new(3) { described_class.new { |clip| clip.text(0, 40, 'II').tspan('II') } }

    images = [paths.values_at(0, 0), paths.values_at(1, 2)].map do |first, second|
      draw do |canvas|
        canvas.g.styles(font_size: 40) { |group| group.rect(100, 50).styles(fill: 'blue', clip_path: first) }
        canvas.g.translate(0, 50).styles(font_size: 20) do |group|
          group.rect(100, 50).styles(fill: 'blue', clip_path: second)
        end
      end
    end

    expect(images[0].export_pixels).to eq(images[1].export_pixels)
    expect(images[0].crop(0, 0, 100, 50).number_colors).to be > 1
    expect(images[0].crop(0, 50, 100, 50).number_colors).to be > 1
  end

  it 'draws a pattern in a shape that uses the same clipping path as its group' do
    path = clip_path(30, 30, 5, 5)
    pattern = Magick::RVG::Pattern.new(40, 40) { |content| content.rect(6, 6, 8, 20).styles(fill: 'blue') }

    image = draw do |canvas|
      canvas.g.styles(clip_path: path) { |group| group.rect(40, 40).styles(fill: pattern, clip_path: path) }
    end

    expect(blue_area(image)).to eq([[8, 14], [20, 26]])
  end

  # ImageMagick limits how many clipping paths it draws.
  it 'does not draw the viewport of the canvas again' do
    image = draw do |canvas|
      1200.times do
        canvas.rvg(5, 5) { |inner| inner.rect(1, 1) }
        canvas.rect(1, 1)
      end
      canvas.rvg(50, 40) do |rvg|
        rvg.rvg(5, 5) { |inner| inner.rect(1, 1) }
        rvg.rect(90, 90).styles(fill: 'blue')
      end
    end

    expect(blue_area(image)).to eq([[0, 50], [0, 40]])
  end

  {
    "in another RVG": ->(canvas) { canvas.rvg(9, 9) },
    "on a scaled canvas": ->(canvas) { canvas.scale(2) }
  }.each do |name, parent|
    it "draws many nested RVGs between other shapes #{name}" do
      rvg = Magick::RVG.new(10, 10) do |canvas|
        container = parent.call(canvas)
        1200.times do
          container.rvg(5, 5) { |inner| inner.rect(1, 1) }
          container.rect(1, 1)
        end
      end

      expect { rvg.draw }.not_to raise_error
    end
  end
end
