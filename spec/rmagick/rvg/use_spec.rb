# frozen_string_literal: true

describe Magick::RVG, '#use' do
  def inner
    described_class.new(20, 20) do |canvas|
      canvas.viewbox(0, 0, 10, 10)
      canvas.rect(5, 5).styles(fill: 'red')
    end
  end

  def draw_with_use(*)
    described_class.new(60, 60) { |canvas| canvas.use(*) }.draw.export_pixels
  end

  # Regression: #use raised DestroyedImageError, because it copied these images. It draws neither.
  it 'draws an RVG after its images are destroyed' do
    background = Magick::Image.new(20, 20)
    drawn = inner
    drawn.background_image = background
    drawn.draw.destroy!
    background.destroy!

    expect(draw_with_use(drawn)).to eq(draw_with_use(inner))
  end

  it 'does not copy the drawn image' do
    drawn = inner
    drawn.draw

    expect(drawn.deep_copy.canvas).to be(nil)
    expect(drawn.canvas).to be_kind_of(Magick::Image)
  end

  # Regression: The copy was frozen too, and raised FrozenError.
  it 'draws a frozen RVG in another size' do
    expect(draw_with_use(inner.freeze, 5, 5, 40, 40)).to eq(draw_with_use(inner, 5, 5, 40, 40))
  end
end
