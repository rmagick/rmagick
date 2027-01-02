# frozen_string_literal: true

require "open3"

RSpec.describe Magick do
  describe '::Magick_delegates' do
    it 'works' do
      expect(Magick::Magick_delegates).to be_instance_of(String)
    end
  end

  describe '::Magick_features' do
    it 'works' do
      expect(Magick::Magick_features).to be_instance_of(String)
    end
  end

  describe '::OpaqueAlpha' do
    it 'works' do
      expect(Magick::OpaqueAlpha).to eq(Magick::QuantumRange)
    end
  end

  describe '::TransparentAlpha' do
    it 'works' do
      expect(Magick::TransparentAlpha).to eq(0)
    end
  end

  describe '::PercentGeometry' do
    it 'works' do
      expect(Magick::PercentGeometry).to be_kind_of(Magick::GeometryValue)
      expect(Magick::PercentGeometry.to_s).to eq('PercentGeometry')
      expect(Magick::PercentGeometry.to_i).to eq(1)
    end
  end

  describe '::AspectGeometry' do
    it 'works' do
      expect(Magick::AspectGeometry).to be_kind_of(Magick::GeometryValue)
      expect(Magick::AspectGeometry.to_s).to eq('AspectGeometry')
      expect(Magick::AspectGeometry.to_i).to eq(2)
    end
  end

  describe '::LessGeometry' do
    it 'works' do
      expect(Magick::LessGeometry).to be_kind_of(Magick::GeometryValue)
      expect(Magick::LessGeometry.to_s).to eq('LessGeometry')
      expect(Magick::LessGeometry.to_i).to eq(3)
    end
  end

  describe '::GreaterGeometry' do
    it 'works' do
      expect(Magick::GreaterGeometry).to be_kind_of(Magick::GeometryValue)
      expect(Magick::GreaterGeometry.to_s).to eq('GreaterGeometry')
      expect(Magick::GreaterGeometry.to_i).to eq(4)
    end
  end

  describe '::AreaGeometry' do
    it 'works' do
      expect(Magick::AreaGeometry).to be_kind_of(Magick::GeometryValue)
      expect(Magick::AreaGeometry.to_s).to eq('AreaGeometry')
      expect(Magick::AreaGeometry.to_i).to eq(5)
    end
  end

  describe '::MinimumGeometry' do
    it 'works' do
      expect(Magick::MinimumGeometry).to be_kind_of(Magick::GeometryValue)
      expect(Magick::MinimumGeometry.to_s).to eq('MinimumGeometry')
      expect(Magick::MinimumGeometry.to_i).to eq(6)
    end
  end

  describe 'Ractor', :slow do
    it 'is supported' do
      expect do
        r = Ractor.new do
          img = Magick::ImageList.new
          img.new_image(200, 200, Magick::GradientFill.new(100, 50, 100, 50, 'khaki1', 'turquoise'))
          img.resize(20, 20)
        end

        if r.respond_to?(:take)
          r.take
        else
          # Ractor#take was replaced at Ruby 4.0.
          # https://bugs.ruby-lang.org/issues/21262
          r.join
        end
      end.not_to raise_error

      expect do
        r = Ractor.new do
          img = Magick::ImageList.new
          img.new_image(40, 40, Magick::HatchFill.new('white', 'lightcyan2'))
          gc = Magick::Draw.new

          gc.font_weight(Magick::NormalWeight)
          gc.font_style(Magick::NormalStyle)
          gc.text(5, 20, "'20,20'")
          gc.draw(img)
        end

        if r.respond_to?(:take)
          r.take
        else
          # Ractor#take was replaced at Ruby 4.0.
          # https://bugs.ruby-lang.org/issues/21262
          r.join
        end
      end.not_to raise_error

      unless RUBY_PLATFORM.include?('mingw')
        # Skip because it causes "`init_formats': unable to register image format 'DMR'" error on Windows
        expect do
          r = Ractor.new do
            Magick.formats # rubocop:disable RSpec/DescribedClass
          end

          if r.respond_to?(:take)
            r.take
          else
            # Ractor#take was replaced at Ruby 4.0.
            # https://bugs.ruby-lang.org/issues/21262
            r.join
          end
        end.not_to raise_error
      end
    end

    it "writes a frozen image that Ractors share" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      image = Magick::Image.read("gradient:red-blue") { |options| options.size = "200x200" }.first
      image.format = "MIFF"
      list = Magick::ImageList.new
      list << image
      Ractor.make_shareable(image)
      Ractor.make_shareable(list)
      expected = image.to_blob { |options| options.format = "PPM" }

      ractors = Array.new(4) do
        Ractor.new(image, list, expected) do |shared, shared_list, blob|
          Array.new(10) do
            Marshal.dump(shared)
            shared_list.to_blob { |options| options.format = "PPM" }
            shared.to_blob { |options| options.format = "PPM" } == blob
          end.all?
        end
      end

      expect(ractors.map { |r| r.respond_to?(:value) ? r.value : r.take }).to all(be(true))
    ensure
      Warning[:experimental] = experimental
    end

    it "draws with a frozen pattern that Ractors share" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      pattern = Magick::Image.read("gradient:red-blue") { |options| options.size = "16x16" }.first
      draw = Magick::Draw.new
      draw.fill_pattern = pattern
      draw.stroke_pattern = pattern
      draw.rectangle(10, 10, 189, 189)
      Ractor.make_shareable(draw)
      Ractor.make_shareable(pattern)
      drawn = Magick::Image.new(200, 200)
      draw.draw(drawn)
      filled = Magick::Image.new(200, 200).texture_flood_fill("white", pattern, 0, 0, Magick::FloodfillMethod)
      expected = [drawn.export_pixels_to_str, filled.export_pixels_to_str]

      ractors = Array.new(4) do
        Ractor.new(draw, pattern, expected) do |shared_draw, texture, pixels|
          Array.new(10) do
            image = Magick::Image.new(200, 200)
            shared_draw.draw(image)
            flooded = Magick::Image.new(200, 200).texture_flood_fill("white", texture, 0, 0, Magick::FloodfillMethod)
            [image.export_pixels_to_str, flooded.export_pixels_to_str] == pixels
          end.all?
        end
      end

      expect(ractors.map { |r| r.respond_to?(:value) ? r.value : r.take }).to all(be(true))
    ensure
      Warning[:experimental] = experimental
    end

    it "computes the signature of a frozen image that Ractors share" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      image = Magick::Image.read("gradient:red-blue") { |options| options.size = "16x16" }.first
      other = image.flip
      Ractor.make_shareable(image)
      Ractor.make_shareable(other)
      expected = [image.signature, image <=> other]

      ractors = Array.new(4) do
        Ractor.new(image, other, expected) do |shared, shared_other, results|
          Array.new(300) { [shared.signature, shared <=> shared_other] == results }.all?
        end
      end

      expect(ractors.map { |r| r.respond_to?(:value) ? r.value : r.take }).to all(be(true))
    ensure
      Warning[:experimental] = experimental
    end

    it "measures text without an image in a Ractor" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      expected = [Magick::Draw.new.get_type_metrics("ABC").width, Magick::Draw.new.get_multiline_type_metrics("A\nB").height]

      ractor = Ractor.new do
        [Magick::Draw.new.get_type_metrics("ABC").width, Magick::Draw.new.get_multiline_type_metrics("A\nB").height]
      end

      expect(ractor.respond_to?(:value) ? ractor.value : ractor.take).to eq(expected)
    ensure
      Warning[:experimental] = experimental
    end

    it "returns enum values in a Ractor" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      values = Magick::ColorspaceType.values
      expected = [Magick::Image.new(1, 1).colorspace, values, values]

      ractor = Ractor.new do
        [Magick::Image.new(1, 1).colorspace, Magick::ColorspaceType.values, Class.new(Magick::ColorspaceType).enum_for(:values).to_a]
      end

      expect(ractor.respond_to?(:value) ? ractor.value : ractor.take).to eq(expected)
    ensure
      Warning[:experimental] = experimental
    end

    it "composites images and sets textures in Ractors" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false

      colors = %w[red green blue yellow]
      expected = colors.map do |color|
        draw = Magick::Draw.new
        draw.composite(0, 0, 4, 4, Magick::Image.new(4, 4) { |options| options.background_color = color })
        image = Magick::Image.new(4, 4)
        draw.draw(image)
        image.export_pixels_to_str
      end

      ractors = colors.each_index.map do |i|
        Ractor.new(colors[i], expected[i]) do |background_color, expected_pixels|
          tile = Magick::Image.new(4, 4) { |options| options.background_color = background_color }
          Magick::Image::Info.new.texture = tile
          Magick::ImageList::Montage.new.texture = tile

          Array.new(20) do
            draw = Magick::Draw.new
            draw.composite(0, 0, 4, 4, tile)
            image = Magick::Image.new(4, 4)
            draw.draw(image)
            image.export_pixels_to_str == expected_pixels
          end.all?
        end
      end

      expect(ractors.map { |r| r.respond_to?(:value) ? r.value : r.take }).to all(be(true))
    ensure
      Warning[:experimental] = experimental
    end

    it "reads the properties of a frozen image that Ractors share" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      image = Magick::Image.read(IMAGE_WITH_PROFILE).first
      20.times { |i| image["key#{i}"] = "value#{i}" }
      Ractor.make_shareable(image)
      expected = [image.dup["EXIF:*"], image.properties, image.dup.enum_for(:each_profile).to_a]

      ractors = Array.new(4) do
        Ractor.new(image, expected) do |shared, results|
          Array.new(50) { [shared["EXIF:*"], shared.properties, shared.enum_for(:each_profile).to_a] == results }.all?
        end
      end

      expect(ractors.map { |r| r.respond_to?(:value) ? r.value : r.take }).to all(be(true))
    ensure
      Warning[:experimental] = experimental
    end

    it "compares a frozen image that Ractors share" do
      experimental = Warning[:experimental]
      Warning[:experimental] = false
      image = Magick::Image.read("gradient:red-blue") { |options| options.size = "64x64" }.first
      others = [image.flip, image.flop, image.negate, image.blur_image(0, 3)]
      Ractor.make_shareable(image)
      others.each { |other| Ractor.make_shareable(other) }
      expected = others.map { |other| image.difference(other) }

      ractors = others.each_index.map do |i|
        Ractor.new(image, others[i], expected[i]) do |shared, other, difference|
          Array.new(100) { shared.difference(other) == difference }.all?
        end
      end

      expect(ractors.map { |r| r.respond_to?(:value) ? r.value : r.take }).to all(be(true))
    ensure
      Warning[:experimental] = experimental
    end

    it "exits while another Ractor uses ImageMagick", if: TestHelpers::RACTOR_SCHEDULING do
      script = <<~RUBY
        Warning[:experimental] = false
        fill = Ractor.make_shareable(Magick::TextureFill.new(Magick::Image.new(300, 300)))
        Ractor.new(fill) do |shared|
          image = Magick::Image.new(2, 2)
          shared.fill(image)
          Ractor.main << :filled
          loop { shared.fill(image) }
        end
        Ractor.receive
        sleep 0.05
      RUBY
      5.times do
        Open3.popen2e(*rmagick_command(script)) do |stdin, output, wait|
          stdin.close
          reader = Thread.new { output.read }
          Process.kill(:KILL, wait.pid) unless wait.join(30)

          expect(wait.value).to be_success, reader.value
        end
      end
    end
  end

  describe '::MANAGED_MEMORY' do
    it 'frees objects that the GC collects while it runs' do
      image = Magick::Image.new(20, 20)

      expect do
        with_gc_stress do
          3.times do
            info = Magick::Image::Info.new
            info.texture = image

            draw = Magick::Draw.new
            draw.composite(0, 0, 5, 5, image)

            list = Magick::ImageList.new
            list << image.copy << image.copy
            list.montage { |options| options.texture = image }

            Magick::KernelInfo.new('Gaussian:1x1')
            Magick::Pixel.new(1, 2, 3)
            Magick::GradientFill.new(0, 0, 1, 1, 'red', 'blue')
            Magick::TextureFill.new(image)
            image.resize(10, 10)
          end
        end
        GC.start
      end.not_to raise_error
    end

    it 'does not run the GC while GC.disable is in effect' do
      image = Magick::Image.new(2000, 1500)

      GC.disable
      count = GC.count
      10.times { image.resize(1000, 750) }
      expect(GC.count).to eq(count)
    ensure
      GC.enable
    end

    it 'finishes a GC in progress when ImageMagick allocates a lot' do
      image = Magick::Image.new(2400, 1600)
      objects = Array.new(200_000) { Object.new }

      state = :none
      5.times do
        GC.start(full_mark: true, immediate_mark: false, immediate_sweep: false)
        state = GC.latest_gc_info(:state)
        break unless state == :none
      end
      expect(state).not_to eq(:none)

      # A resize can start another GC after it finished one. The next resize finishes that GC, since
      # each resize of this size allocates more than gc_check_interval (16MB), even without HDRI.
      states = Array.new(10) do
        image.resize(1200, 800)
        GC.latest_gc_info(:state)
      end
      expect(states.each_cons(2)).to all(include(:none))
      expect(objects.size).to eq(200_000)
    end
  end
end
